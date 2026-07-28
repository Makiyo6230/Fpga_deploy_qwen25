#!/usr/bin/env python3
"""Export one Qwen2.5 layer's attention o_proj weight as fp32 NumPy."""
from __future__ import annotations

import argparse
import json
import struct
from pathlib import Path

import numpy as np


def load_header(path: Path) -> tuple[dict, int]:
    with path.open("rb") as stream:
        size = struct.unpack("<Q", stream.read(8))[0]
        header = json.loads(stream.read(size).decode("utf-8"))
    return header, 8 + size


def find_shard(model_dir: Path, tensor_name: str) -> Path:
    indexes = sorted(model_dir.glob("*.safetensors.index.json"))
    if indexes:
        mapping = json.loads(indexes[0].read_text(encoding="utf-8"))["weight_map"]
        return model_dir / mapping[tensor_name]
    for shard in sorted(model_dir.glob("*.safetensors")):
        header, _ = load_header(shard)
        if tensor_name in header:
            return shard
    raise KeyError(f"tensor not found: {tensor_name}")


def read_fp32(model_dir: Path, tensor_name: str) -> np.ndarray:
    shard = find_shard(model_dir, tensor_name)
    header, data_start = load_header(shard)
    meta = header[tensor_name]
    shape = tuple(int(value) for value in meta["shape"])
    count = int(np.prod(shape))
    begin, end = meta["data_offsets"]
    with shard.open("rb") as stream:
        stream.seek(data_start + begin)
        raw = stream.read(end - begin)
    if meta["dtype"] == "BF16":
        values = (np.frombuffer(raw, dtype="<u2", count=count).astype(np.uint32)
                  << 16).view(np.float32)
    elif meta["dtype"] == "F16":
        values = np.frombuffer(raw, dtype="<f2", count=count).astype(np.float32)
    elif meta["dtype"] == "F32":
        values = np.frombuffer(raw, dtype="<f4", count=count).copy()
    else:
        raise NotImplementedError(meta["dtype"])
    return values.reshape(shape)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("model_dir", type=Path)
    parser.add_argument("--layer", type=int, default=0)
    parser.add_argument("--out-dir", type=Path, default=Path("layer0_o_proj"))
    args = parser.parse_args()

    name = f"model.layers.{args.layer}.self_attn.o_proj.weight"
    weight = read_fp32(args.model_dir, name).astype(np.float32)
    if weight.shape != (896, 896):
        raise ValueError(f"unexpected {name} shape: {weight.shape}")
    args.out_dir.mkdir(parents=True, exist_ok=True)
    output = args.out_dir / "o_proj.weight.npy"
    np.save(output, weight)
    print(f"[export] {name} shape={weight.shape} -> {output}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
