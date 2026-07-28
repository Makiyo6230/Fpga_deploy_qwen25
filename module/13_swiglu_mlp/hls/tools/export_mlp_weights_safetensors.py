#!/usr/bin/env python
# -*- coding: utf-8 -*-
"""
Extract the three SwiGLU-MLP weights of one layer straight out of
model.safetensors and write them as fp16 .bin into src/../data.

Needs no torch / transformers / safetensors package: the safetensors
container is parsed by hand with the standard library plus numpy.

Exports (PyTorch nn.Linear.weight, layout [out, in], row-major):
  model.layers.{L}.mlp.gate_proj.weight : [I=4864, H=896] -> w_gate.bin
  model.layers.{L}.mlp.up_proj.weight   : [I=4864, H=896] -> w_up.bin
  model.layers.{L}.mlp.down_proj.weight : [H=896, I=4864] -> w_down.bin

The stored dtype is BF16. BF16 is just the upper 16 bits of a float32, so
shifting left by 16 converts it to FP32 losslessly.

Usage:
  python export_mlp_weights_safetensors.py            # layer 0, default paths
  python export_mlp_weights_safetensors.py --layer 5
"""
import argparse
import json
import struct
from pathlib import Path

import numpy as np

# safetensors dtype -> numpy dtype used for reading (BF16 handled separately)
_ST_DTYPE = {
    "F32": np.float32, "F16": np.float16, "F64": np.float64,
    "I64": np.int64, "I32": np.int32, "I16": np.int16, "I8": np.int8,
    "U8": np.uint8, "BF16": None,  # BF16 needs special handling
}


TINY_FP16 = 6.103515625e-05  # smallest normal fp16


def to_fp16_flushed(arr):
    """Convert to fp16, flushing subnormals to zero.

    The hardware h2f() treats subnormals as zero (this saves a variable-shift
    normalization circuit), so the same is done here to keep both sides
    bit-identical. Measured: only 0.23~0.29% of the weights land in that
    range, and flushing them costs at most 6.08e-5.
    """
    a = arr.astype(np.float32).copy()
    a[np.abs(a) < TINY_FP16] = 0.0
    return a.astype(np.float16)


def read_tensor(path, header, data_start, name):
    """Read one tensor using the offsets in the header, return float32 numpy."""
    info = header[name]
    dtype = info["dtype"]
    shape = info["shape"]
    start, end = info["data_offsets"]
    with open(path, "rb") as f:
        f.seek(data_start + start)
        raw = f.read(end - start)
    if dtype == "BF16":
        u16 = np.frombuffer(raw, dtype=np.uint16)
        # BF16 -> FP32: the 16 stored bits are the high half, pad the low half
        f32 = (u16.astype(np.uint32) << 16).view(np.float32)
        arr = f32.reshape(shape)
    else:
        np_dt = _ST_DTYPE.get(dtype)
        if np_dt is None:
            raise ValueError(f"unsupported dtype {dtype} for {name}")
        arr = np.frombuffer(raw, dtype=np_dt).reshape(shape).astype(np.float32)
    return np.ascontiguousarray(arr, dtype=np.float32)


def main():
    here = Path(__file__).resolve()
    default_model = Path(
        r"C:/Users/26382/.cache/modelscope/models/"
        r"Qwen--Qwen2.5-0.5B-Instruct/snapshots/master/model.safetensors"
    )
    default_out = here.parents[1] / "data"  # .../mlp_hls/data

    ap = argparse.ArgumentParser()
    ap.add_argument("--model", default=str(default_model),
                    help="path to model.safetensors")
    ap.add_argument("--layer", type=int, default=0)
    ap.add_argument("--out", default=str(default_out))
    args = ap.parse_args()

    model = Path(args.model)
    out = Path(args.out)
    out.mkdir(parents=True, exist_ok=True)

    # parse the safetensors header: 8-byte length, then a JSON blob
    with open(model, "rb") as f:
        n = struct.unpack("<Q", f.read(8))[0]
        header = json.loads(f.read(n))
    data_start = 8 + n

    L = args.layer
    jobs = {
        "w_gate.bin": f"model.layers.{L}.mlp.gate_proj.weight",
        "w_up.bin":   f"model.layers.{L}.mlp.up_proj.weight",
        "w_down.bin": f"model.layers.{L}.mlp.down_proj.weight",
    }
    for bin_name, tensor_name in jobs.items():
        if tensor_name not in header:
            raise KeyError(f"{tensor_name} is not in the weight file")
        arr = read_tensor(model, header, data_start, tensor_name)
        arr = to_fp16_flushed(arr)
        arr.tofile(out / bin_name)
        print(f"{tensor_name}  {tuple(arr.shape)} {header[tensor_name]['dtype']}"
              f" -> {bin_name}  ({arr.size} floats)")

    print(f"\nDone, weights written to: {out}")
    print("Expected: w_gate/w_up = (4864, 896), w_down = (896, 4864)")


if __name__ == "__main__":
    main()
