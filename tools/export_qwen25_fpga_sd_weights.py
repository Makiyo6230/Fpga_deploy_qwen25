#!/usr/bin/env python3
"""Export all static Qwen2.5-0.5B FPGA weights to an SD-card directory.

The script reads safetensors directly with Python + NumPy, writes the binary
files consumed by the PS SD loader, and emits both a JSON manifest and a C
autogen header. It preserves the same tensor layout used by the current TCP
path: PyTorch Linear weights stay [out_features, in_features], row-major.
"""
from __future__ import annotations

import argparse
import json
import math
import struct
import zlib
from dataclasses import dataclass
from pathlib import Path
from typing import Iterable

import numpy as np


MODEL = "Qwen2.5-0.5B-Instruct"
HIDDEN = 896
VOCAB = 151_936
INTERMEDIATE = 4_864
NUM_LAYERS = 24
KV_DIM = 128

LAYER_NONE = 0xFFFFFFFF

KIND_VALUES = {
    "FPGA_WEIGHT_SHARED_EMBED_LMHEAD": 0,
    "FPGA_WEIGHT_LAYER_QKV_WQ": 1,
    "FPGA_WEIGHT_LAYER_QKV_WK": 2,
    "FPGA_WEIGHT_LAYER_QKV_WV": 3,
    "FPGA_WEIGHT_LAYER_QKV_BQ": 4,
    "FPGA_WEIGHT_LAYER_QKV_BK": 5,
    "FPGA_WEIGHT_LAYER_QKV_BV": 6,
    "FPGA_WEIGHT_LAYER_ATTN_OUT": 7,
    "FPGA_WEIGHT_LAYER_MLP_GATE": 8,
    "FPGA_WEIGHT_LAYER_MLP_UP": 9,
    "FPGA_WEIGHT_LAYER_MLP_DOWN": 10,
    "FPGA_WEIGHT_LAYER_RMS_IN": 11,
    "FPGA_WEIGHT_LAYER_RMS_POST": 12,
    "FPGA_WEIGHT_FINAL_NORM": 13,
}

LAYER_OFFSETS = {
    "FPGA_WEIGHT_LAYER_QKV_WQ": 0x000000,
    "FPGA_WEIGHT_LAYER_QKV_WK": 0x188000,
    "FPGA_WEIGHT_LAYER_QKV_WV": 0x1C0000,
    "FPGA_WEIGHT_LAYER_QKV_BQ": 0x1F8000,
    "FPGA_WEIGHT_LAYER_QKV_BK": 0x1F8700,
    "FPGA_WEIGHT_LAYER_QKV_BV": 0x1F8800,
    "FPGA_WEIGHT_LAYER_ATTN_OUT": 0x200000,
    "FPGA_WEIGHT_LAYER_MLP_GATE": 0x388000,
    "FPGA_WEIGHT_LAYER_MLP_UP": 0xBD8000,
    "FPGA_WEIGHT_LAYER_MLP_DOWN": 0x1428000,
    "FPGA_WEIGHT_LAYER_RMS_IN": 0x1C78000,
    "FPGA_WEIGHT_LAYER_RMS_POST": 0x1C78700,
}

TINY_FP16 = np.float32(6.103515625e-05)


@dataclass(frozen=True)
class TensorSpec:
    kind: str
    layer_id: int
    tensor_name: str | None
    filename: str
    dtype: str
    shape: tuple[int, ...]
    ddr_addr: int
    zero_if_missing: bool = False


def load_header(path: Path) -> tuple[dict, int]:
    with path.open("rb") as stream:
        header_size = struct.unpack("<Q", stream.read(8))[0]
        header = json.loads(stream.read(header_size).decode("utf-8"))
    return header, 8 + header_size


def find_safetensors(model_path: Path) -> list[Path]:
    if model_path.is_file():
        return [model_path]
    shards = sorted(model_path.glob("*.safetensors"))
    if not shards:
        raise FileNotFoundError(f"No .safetensors files found under {model_path}")
    return shards


def build_weight_map(model_path: Path, shards: Iterable[Path]) -> dict[str, Path]:
    if model_path.is_dir():
        indexes = sorted(model_path.glob("*.safetensors.index.json"))
        if indexes:
            index = json.loads(indexes[0].read_text(encoding="utf-8"))
            return {
                name: model_path / filename
                for name, filename in index.get("weight_map", {}).items()
            }

    result: dict[str, Path] = {}
    for shard in shards:
        header, _ = load_header(shard)
        for name in header:
            if name != "__metadata__":
                result[name] = shard
    return result


def read_tensor_fp32(weight_map: dict[str, Path], tensor_name: str) -> np.ndarray:
    if tensor_name not in weight_map:
        raise KeyError(f"tensor not found: {tensor_name}")

    shard = weight_map[tensor_name]
    header, data_start = load_header(shard)
    meta = header[tensor_name]
    shape = tuple(int(v) for v in meta["shape"])
    count = math.prod(shape)
    begin, end = (int(v) for v in meta["data_offsets"])

    with shard.open("rb") as stream:
        stream.seek(data_start + begin)
        raw = stream.read(end - begin)

    dtype = meta["dtype"]
    if dtype == "BF16":
        values = (np.frombuffer(raw, dtype="<u2", count=count).astype(np.uint32) << 16).view(np.float32)
    elif dtype == "F16":
        values = np.frombuffer(raw, dtype="<f2", count=count).astype(np.float32)
    elif dtype == "F32":
        values = np.frombuffer(raw, dtype="<f4", count=count).copy()
    else:
        raise NotImplementedError(f"unsupported safetensors dtype {dtype} for {tensor_name}")
    return np.ascontiguousarray(values.reshape(shape), dtype=np.float32)


def to_fp16_le_bytes(values: np.ndarray) -> bytes:
    arr = np.asarray(values, dtype=np.float32).copy()
    arr[np.abs(arr) < TINY_FP16] = 0.0
    return arr.astype("<f2", copy=False).tobytes(order="C")


def to_bf16_le_bytes(values: np.ndarray) -> bytes:
    arr = np.asarray(values, dtype=np.float32)
    u32 = arr.view(np.uint32)
    # Round-to-nearest-even when truncating fp32 to bf16.
    lsb = (u32 >> 16) & 1
    rounded = u32 + np.uint32(0x7FFF) + lsb.astype(np.uint32)
    bf16 = (rounded >> 16).astype("<u2", copy=False)
    return bf16.tobytes(order="C")


def expected_bytes(shape: tuple[int, ...], dtype: str) -> int:
    return math.prod(shape) * 2


def write_payload(path: Path, payload: bytes, expected_size: int) -> int:
    if len(payload) != expected_size:
        raise ValueError(f"{path.name}: expected {expected_size} bytes, got {len(payload)}")
    path.write_bytes(payload)
    return zlib.crc32(payload) & 0xFFFFFFFF


def layer_addr(layer: int, layer_base: int, layer_stride: int, kind: str) -> int:
    return layer_base + layer * layer_stride + LAYER_OFFSETS[kind]


def make_specs(args: argparse.Namespace) -> list[TensorSpec]:
    specs: list[TensorSpec] = [
        TensorSpec(
            "FPGA_WEIGHT_SHARED_EMBED_LMHEAD",
            LAYER_NONE,
            "model.embed_tokens.weight",
            "shared_embedding_lm_head.fp16.bin",
            "fp16_le",
            (VOCAB, HIDDEN),
            args.ddr_base,
        )
    ]

    for layer in range(args.num_layers):
        prefix = f"model.layers.{layer}"
        specs.extend(
            [
                TensorSpec("FPGA_WEIGHT_LAYER_QKV_WQ", layer, f"{prefix}.self_attn.q_proj.weight", f"layer{layer:02d}.qkv.wq.bf16.bin", "bf16_le", (HIDDEN, HIDDEN), layer_addr(layer, args.layer_base, args.layer_stride, "FPGA_WEIGHT_LAYER_QKV_WQ")),
                TensorSpec("FPGA_WEIGHT_LAYER_QKV_WK", layer, f"{prefix}.self_attn.k_proj.weight", f"layer{layer:02d}.qkv.wk.bf16.bin", "bf16_le", (KV_DIM, HIDDEN), layer_addr(layer, args.layer_base, args.layer_stride, "FPGA_WEIGHT_LAYER_QKV_WK")),
                TensorSpec("FPGA_WEIGHT_LAYER_QKV_WV", layer, f"{prefix}.self_attn.v_proj.weight", f"layer{layer:02d}.qkv.wv.bf16.bin", "bf16_le", (KV_DIM, HIDDEN), layer_addr(layer, args.layer_base, args.layer_stride, "FPGA_WEIGHT_LAYER_QKV_WV")),
                TensorSpec("FPGA_WEIGHT_LAYER_QKV_BQ", layer, f"{prefix}.self_attn.q_proj.bias", f"layer{layer:02d}.qkv.bq.bf16.bin", "bf16_le", (HIDDEN,), layer_addr(layer, args.layer_base, args.layer_stride, "FPGA_WEIGHT_LAYER_QKV_BQ"), zero_if_missing=True),
                TensorSpec("FPGA_WEIGHT_LAYER_QKV_BK", layer, f"{prefix}.self_attn.k_proj.bias", f"layer{layer:02d}.qkv.bk.bf16.bin", "bf16_le", (KV_DIM,), layer_addr(layer, args.layer_base, args.layer_stride, "FPGA_WEIGHT_LAYER_QKV_BK"), zero_if_missing=True),
                TensorSpec("FPGA_WEIGHT_LAYER_QKV_BV", layer, f"{prefix}.self_attn.v_proj.bias", f"layer{layer:02d}.qkv.bv.bf16.bin", "bf16_le", (KV_DIM,), layer_addr(layer, args.layer_base, args.layer_stride, "FPGA_WEIGHT_LAYER_QKV_BV"), zero_if_missing=True),
                TensorSpec("FPGA_WEIGHT_LAYER_ATTN_OUT", layer, f"{prefix}.self_attn.o_proj.weight", f"layer{layer:02d}.attn_out.weight.bf16.bin", "bf16_le", (HIDDEN, HIDDEN), layer_addr(layer, args.layer_base, args.layer_stride, "FPGA_WEIGHT_LAYER_ATTN_OUT")),
                TensorSpec("FPGA_WEIGHT_LAYER_MLP_GATE", layer, f"{prefix}.mlp.gate_proj.weight", f"layer{layer:02d}.mlp.gate.fp16.bin", "fp16_le", (INTERMEDIATE, HIDDEN), layer_addr(layer, args.layer_base, args.layer_stride, "FPGA_WEIGHT_LAYER_MLP_GATE")),
                TensorSpec("FPGA_WEIGHT_LAYER_MLP_UP", layer, f"{prefix}.mlp.up_proj.weight", f"layer{layer:02d}.mlp.up.fp16.bin", "fp16_le", (INTERMEDIATE, HIDDEN), layer_addr(layer, args.layer_base, args.layer_stride, "FPGA_WEIGHT_LAYER_MLP_UP")),
                TensorSpec("FPGA_WEIGHT_LAYER_MLP_DOWN", layer, f"{prefix}.mlp.down_proj.weight", f"layer{layer:02d}.mlp.down.fp16.bin", "fp16_le", (HIDDEN, INTERMEDIATE), layer_addr(layer, args.layer_base, args.layer_stride, "FPGA_WEIGHT_LAYER_MLP_DOWN")),
                TensorSpec("FPGA_WEIGHT_LAYER_RMS_IN", layer, f"{prefix}.input_layernorm.weight", f"layer{layer:02d}.input_layernorm.weight.bf16.bin", "bf16_le", (HIDDEN,), layer_addr(layer, args.layer_base, args.layer_stride, "FPGA_WEIGHT_LAYER_RMS_IN")),
                TensorSpec("FPGA_WEIGHT_LAYER_RMS_POST", layer, f"{prefix}.post_attention_layernorm.weight", f"layer{layer:02d}.post_attention_layernorm.weight.bf16.bin", "bf16_le", (HIDDEN,), layer_addr(layer, args.layer_base, args.layer_stride, "FPGA_WEIGHT_LAYER_RMS_POST")),
            ]
        )

    specs.append(
        TensorSpec(
            "FPGA_WEIGHT_FINAL_NORM",
            LAYER_NONE,
            "model.norm.weight",
            "final_norm.weight.bf16.bin",
            "bf16_le",
            (HIDDEN,),
            args.final_norm_addr,
        )
    )
    return specs


def export_one(out_dir: Path, weight_map: dict[str, Path], spec: TensorSpec) -> dict:
    if spec.tensor_name in weight_map:
        tensor = read_tensor_fp32(weight_map, spec.tensor_name)
    elif spec.zero_if_missing:
        tensor = np.zeros(spec.shape, dtype=np.float32)
        print(f"[zero] {spec.tensor_name} missing, writing zeros")
    else:
        raise KeyError(f"required tensor missing: {spec.tensor_name}")

    if tuple(tensor.shape) != spec.shape:
        raise ValueError(f"{spec.tensor_name}: expected shape {spec.shape}, got {tensor.shape}")

    payload = to_fp16_le_bytes(tensor) if spec.dtype == "fp16_le" else to_bf16_le_bytes(tensor)
    size = expected_bytes(spec.shape, spec.dtype)
    crc = write_payload(out_dir / spec.filename, payload, size)
    print(f"[export] {spec.tensor_name or '<zeros>':56s} -> {spec.filename:44s} bytes={size}")

    return {
        "id": spec.filename.removesuffix(".bin"),
        "kind": spec.kind,
        "layer_id": spec.layer_id,
        "file": spec.filename,
        "dtype": spec.dtype,
        "shape": list(spec.shape),
        "bytes": size,
        "ddr_addr": f"0x{spec.ddr_addr:08X}",
        "crc32": f"0x{crc:08X}",
    }


def write_c_header(path: Path, entries: list[dict], args: argparse.Namespace) -> None:
    lines = [
        "/* Auto-generated by tools/export_qwen25_fpga_sd_weights.py. */",
        "#ifndef FPGA_SD_WEIGHT_MANIFEST_AUTOGEN_H_",
        "#define FPGA_SD_WEIGHT_MANIFEST_AUTOGEN_H_",
        "",
        "#include <stdint.h>",
        "#include \"fpga_weight_registry.h\"",
        "",
        f"#define FPGA_SD_WEIGHT_MODEL_NAME \"{MODEL}\"",
        f"#define FPGA_SD_WEIGHT_NUM_LAYERS {args.num_layers}U",
        f"#define FPGA_SD_WEIGHT_TOTAL_BYTES {sum(e['bytes'] for e in entries)}ULL",
        f"#define FPGA_SHARED_EMBED_LMHEAD_ADDR 0x{args.ddr_base:08X}ULL",
        f"#define FPGA_LAYER_WEIGHT_BASE 0x{args.layer_base:08X}ULL",
        f"#define FPGA_LAYER_WEIGHT_STRIDE 0x{args.layer_stride:08X}ULL",
        f"#define FPGA_FINAL_NORM_ADDR 0x{args.final_norm_addr:08X}ULL",
        "",
        "typedef struct {",
        "    fpga_weight_kind_t kind;",
        "    uint32_t layer_id;",
        "    const char *path;",
        "    uint64_t ddr_addr;",
        "    uint32_t bytes;",
        "    uint32_t crc32;",
        "} fpga_sd_weight_entry_t;",
        "",
        f"#define FPGA_SD_WEIGHT_ENTRY_COUNT {len(entries)}U",
        "static const fpga_sd_weight_entry_t g_fpga_sd_weight_entries[FPGA_SD_WEIGHT_ENTRY_COUNT] = {",
    ]
    for e in entries:
        layer = "FPGA_WEIGHT_LAYER_NONE" if e["layer_id"] == LAYER_NONE else f"{e['layer_id']}U"
        lines.append(
            f"    {{ {e['kind']}, {layer}, \"0:/qwen25_weights/{e['file']}\", "
            f"{e['ddr_addr']}ULL, {e['bytes']}U, {e['crc32']}U }},"
        )
    lines.extend(["};", "", "#endif"])
    path.write_text("\n".join(lines) + "\n", encoding="ascii")


def write_sha256_hint(out_dir: Path) -> None:
    hint = (
        "Generate SHA256SUMS after copying/writing all files:\n"
        "  Linux/Orin: (cd qwen25_weights && sha256sum *.bin > SHA256SUMS.txt)\n"
        "  Windows PowerShell: Get-ChildItem *.bin | Get-FileHash -Algorithm SHA256\n"
    )
    (out_dir / "README_SHA256.txt").write_text(hint, encoding="ascii")


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--model-path", type=Path, required=True, help="Qwen2.5 model directory or safetensors file")
    parser.add_argument("--out-dir", type=Path, required=True, help="SD-card qwen25_weights output directory")
    parser.add_argument("--num-layers", type=int, default=NUM_LAYERS)
    parser.add_argument("--ddr-base", type=lambda s: int(s, 0), default=0x40000000)
    parser.add_argument("--layer-base", type=lambda s: int(s, 0), default=0x50400000)
    parser.add_argument("--layer-stride", type=lambda s: int(s, 0), default=0x01D00000)
    parser.add_argument("--final-norm-addr", type=lambda s: int(s, 0), default=0x7BC00000)
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    args.out_dir.mkdir(parents=True, exist_ok=True)

    shards = find_safetensors(args.model_path)
    weight_map = build_weight_map(args.model_path, shards)
    specs = make_specs(args)

    entries = [export_one(args.out_dir, weight_map, spec) for spec in specs]

    manifest = {
        "format": "qwen25_fpga_sd_weights_v1",
        "model": MODEL,
        "hidden_size": HIDDEN,
        "vocab_size": VOCAB,
        "intermediate_size": INTERMEDIATE,
        "num_layers": args.num_layers,
        "embedding_lm_head_tied": True,
        "total_weight_bytes": sum(e["bytes"] for e in entries),
        "entries": entries,
    }
    (args.out_dir / "manifest.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")
    write_c_header(args.out_dir / "fpga_sd_weight_manifest_autogen.h", entries, args)
    write_sha256_hint(args.out_dir)

    print(f"\nDone. Wrote {len(entries)} weight files to {args.out_dir}")
    print(f"Total static weight bytes: {manifest['total_weight_bytes']}")
    print("Copy fpga_sd_weight_manifest_autogen.h into the PS project include path.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
