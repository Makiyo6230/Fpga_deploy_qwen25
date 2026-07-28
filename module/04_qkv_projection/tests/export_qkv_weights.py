#!/usr/bin/env python3
"""Export Q/K/V projection weights for one layer from a Qwen2.5 safetensors model.

Reads model.safetensors directly (header + raw bytes), extracts:
    model.layers.<L>.self_attn.{q,k,v}_proj.{weight,bias}
converts BF16 -> fp32, and saves them as .npy files named exactly how
module4_qkv/qkv_reference.py expects:
    q_proj.weight.npy [896,896]   q_proj.bias.npy [896]
    k_proj.weight.npy [128,896]   k_proj.bias.npy [128]
    v_proj.weight.npy [128,896]   v_proj.bias.npy [128]

Only depends on numpy (no torch / safetensors needed), so it runs anywhere
the model files are present.

Usage:
    python export_qkv_weights.py /path/to/Qwen2.5-0.5B-Instruct \
        --layer 0 --out-dir layer0_qkv
"""
from __future__ import annotations

import argparse
import json
import struct
from pathlib import Path

import numpy as np


def load_st_header(path: Path) -> tuple[dict, int]:
    """Return (header_dict, data_start_offset) for a safetensors file."""
    with path.open("rb") as f:
        header_size = struct.unpack("<Q", f.read(8))[0]
        header = json.loads(f.read(header_size).decode("utf-8"))
    data_start = 8 + header_size
    return header, data_start


def find_tensor_file(model_dir: Path, name: str) -> Path:
    """Locate which .safetensors shard holds `name` (single-file or sharded)."""
    index_files = sorted(model_dir.glob("*.safetensors.index.json"))
    if index_files:
        index = json.loads(index_files[0].read_text(encoding="utf-8"))
        wmap = index.get("weight_map", {})
        if name in wmap:
            return model_dir / wmap[name]
    shards = sorted(model_dir.glob("*.safetensors"))
    if len(shards) == 1:
        return shards[0]
    # Fallback: scan every shard header for the name.
    for shard in shards:
        header, _ = load_st_header(shard)
        if name in header:
            return shard
    raise KeyError(f"tensor not found in any shard: {name}")


def bf16_bytes_to_fp32(raw: bytes, count: int) -> np.ndarray:
    """Decode raw little-endian BF16 bytes to fp32.

    BF16 = top 16 bits of an IEEE-754 fp32. Reconstruct fp32 by placing the
    16-bit pattern into the high half of a uint32 and reinterpreting.
    """
    u16 = np.frombuffer(raw, dtype="<u2", count=count).astype(np.uint32)
    u32 = u16 << 16
    return u32.view(np.float32).copy()


DTYPE_READERS = {
    "F32": lambda raw, n: np.frombuffer(raw, dtype="<f4", count=n).astype(np.float32),
    "F16": lambda raw, n: np.frombuffer(raw, dtype="<f2", count=n).astype(np.float32),
    "BF16": bf16_bytes_to_fp32,
}


def read_tensor_fp32(model_dir: Path, name: str) -> np.ndarray:
    shard = find_tensor_file(model_dir, name)
    header, data_start = load_st_header(shard)
    if name not in header:
        raise KeyError(f"{name} not in {shard.name}")
    meta = header[name]
    dtype = meta["dtype"]
    shape = tuple(int(d) for d in meta["shape"])
    begin, end = meta["data_offsets"]
    count = 1
    for d in shape:
        count *= d
    if count == 0:
        return np.zeros(shape, np.float32)

    with shard.open("rb") as f:
        f.seek(data_start + begin)
        raw = f.read(end - begin)

    reader = DTYPE_READERS.get(dtype)
    if reader is None:
        raise NotImplementedError(f"dtype {dtype} not supported for {name}")
    flat = reader(raw, count)
    return flat.reshape(shape)


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("model_dir", type=Path, help="local Qwen2.5 model directory")
    p.add_argument("--layer", type=int, default=0)
    p.add_argument("--out-dir", type=Path, default=Path("layer0_qkv"))
    args = p.parse_args()

    args.out_dir.mkdir(parents=True, exist_ok=True)
    L = args.layer
    prefix = f"model.layers.{L}.self_attn"

    tensors = {
        "q_proj.weight": f"{prefix}.q_proj.weight",
        "q_proj.bias":   f"{prefix}.q_proj.bias",
        "k_proj.weight": f"{prefix}.k_proj.weight",
        "k_proj.bias":   f"{prefix}.k_proj.bias",
        "v_proj.weight": f"{prefix}.v_proj.weight",
        "v_proj.bias":   f"{prefix}.v_proj.bias",
    }

    for out_name, tensor_name in tensors.items():
        arr = read_tensor_fp32(args.model_dir, tensor_name).astype(np.float32)
        out_path = args.out_dir / f"{out_name}.npy"
        np.save(out_path, arr)
        print(f"[export] {tensor_name:48s} shape={str(arr.shape):14s} -> {out_path}")

    print(f"\nDone. Point qkv_reference.py at it:\n"
          f"  python qkv_reference.py --dump-bin --weights-dir {args.out_dir}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
