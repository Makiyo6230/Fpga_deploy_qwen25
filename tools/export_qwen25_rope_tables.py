"""Export Qwen2.5 RoPE cos/sin lookup tables for board-side SD preload.

This script is intentionally separate from export_qwen25_fpga_sd_weights.py.
It only writes RoPE sidecar files and does not modify existing model weight
files or the main SD weight manifest.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import zlib
from pathlib import Path

import numpy as np


DEFAULT_MAX_SEQ_LEN = 2048
DEFAULT_COS_NAME = "rope_cos.bf16.bin"
DEFAULT_SIN_NAME = "rope_sin.bf16.bin"
DEFAULT_MANIFEST_NAME = "rope_tables_manifest.json"


def load_config(model_path: Path | None) -> dict:
    if model_path is None:
        return {}
    config_path = model_path / "config.json" if model_path.is_dir() else model_path
    if not config_path.exists():
        raise FileNotFoundError(f"config.json not found: {config_path}")
    return json.loads(config_path.read_text(encoding="utf-8"))


def resolve_head_dim(config: dict, requested: int) -> int:
    if requested > 0:
        return requested
    if "head_dim" in config:
        return int(config["head_dim"])
    hidden_size = int(config["hidden_size"])
    num_heads = int(config["num_attention_heads"])
    if hidden_size % num_heads != 0:
        raise ValueError(f"hidden_size={hidden_size} is not divisible by num_attention_heads={num_heads}")
    return hidden_size // num_heads


def to_bf16_le_bytes(values: np.ndarray) -> bytes:
    fp32 = np.ascontiguousarray(values.astype(np.float32, copy=False))
    bits = fp32.view(np.uint32)
    lsb = (bits >> 16) & 1
    rounded = bits + np.uint32(0x7FFF) + lsb
    bf16 = (rounded >> 16).astype("<u2", copy=False)
    return bf16.tobytes(order="C")


def apply_runtime_dtype(values: np.ndarray, runtime_dtype: str) -> np.ndarray:
    if runtime_dtype == "float16":
        return values.astype(np.float16).astype(np.float32)
    if runtime_dtype == "float32":
        return values.astype(np.float32, copy=False)
    if runtime_dtype == "bfloat16":
        return values.astype(np.float32, copy=False)
    raise ValueError(f"unsupported runtime dtype: {runtime_dtype}")


def build_rope_tables(
    max_seq_len: int,
    head_dim: int,
    rope_theta: float,
    runtime_dtype: str,
) -> tuple[np.ndarray, np.ndarray]:
    if max_seq_len <= 0:
        raise ValueError("max_seq_len must be positive")
    if head_dim <= 0 or (head_dim % 2) != 0:
        raise ValueError("head_dim must be a positive even number")
    positions = np.arange(max_seq_len, dtype=np.float32)
    dims = np.arange(0, head_dim, 2, dtype=np.float32)
    inv_freq = 1.0 / (np.float32(rope_theta) ** (dims / np.float32(head_dim)))
    freqs = np.outer(positions, inv_freq).astype(np.float32, copy=False)
    emb = np.concatenate([freqs, freqs], axis=-1)
    return (
        apply_runtime_dtype(np.cos(emb).astype(np.float32), runtime_dtype),
        apply_runtime_dtype(np.sin(emb).astype(np.float32), runtime_dtype),
    )


def write_new_file(path: Path, payload: bytes, overwrite: bool) -> dict[str, object]:
    if path.exists() and not overwrite:
        raise FileExistsError(f"{path} already exists; pass --overwrite to replace RoPE sidecar files")
    tmp_path = path.with_suffix(path.suffix + ".tmp")
    tmp_path.write_bytes(payload)
    tmp_path.replace(path)
    return {
        "file": path.name,
        "bytes": len(payload),
        "crc32": f"0x{zlib.crc32(payload) & 0xFFFFFFFF:08X}",
        "sha256": hashlib.sha256(payload).hexdigest(),
    }


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--model-path", type=Path, help="Qwen2.5 model directory containing config.json")
    parser.add_argument("--out-dir", type=Path, required=True, help="Existing SD-card qwen25_weights output directory")
    parser.add_argument("--max-seq-len", type=int, default=DEFAULT_MAX_SEQ_LEN)
    parser.add_argument("--head-dim", type=int, default=0, help="0 means read head_dim from config")
    parser.add_argument("--rope-theta", type=float, default=0.0, help="0 means read rope_theta from config")
    parser.add_argument("--cos-name", default=DEFAULT_COS_NAME)
    parser.add_argument("--sin-name", default=DEFAULT_SIN_NAME)
    parser.add_argument("--manifest-name", default=DEFAULT_MANIFEST_NAME)
    parser.add_argument(
        "--runtime-dtype",
        choices=["float16", "bfloat16", "float32"],
        default="float16",
        help="Match the dtype used by qwen2_generate_fpga before the RoPE table is quantized to bf16 for the board.",
    )
    parser.add_argument("--overwrite", action="store_true", help="Replace existing RoPE sidecar files")
    return parser.parse_args()


def main() -> int:
    args = parse_args()
    if args.model_path is None:
        config = {}
    else:
        config = load_config(args.model_path)
    if not config and (args.head_dim <= 0 or args.rope_theta == 0.0):
        raise ValueError("pass --model-path with config.json, or pass both --head-dim and --rope-theta")
    head_dim = resolve_head_dim(config, args.head_dim)
    rope_theta = float(config.get("rope_theta", 1000000.0)) if args.rope_theta == 0.0 else args.rope_theta

    args.out_dir.mkdir(parents=True, exist_ok=True)
    cos, sin = build_rope_tables(args.max_seq_len, head_dim, rope_theta, args.runtime_dtype)
    cos_payload = to_bf16_le_bytes(cos)
    sin_payload = to_bf16_le_bytes(sin)

    cos_entry = write_new_file(args.out_dir / args.cos_name, cos_payload, args.overwrite)
    sin_entry = write_new_file(args.out_dir / args.sin_name, sin_payload, args.overwrite)
    manifest = {
        "format": "qwen25_fpga_rope_tables_v1",
        "source_config": (
            str((args.model_path / "config.json") if args.model_path.is_dir() else args.model_path)
            if args.model_path is not None
            else None
        ),
        "max_seq_len": args.max_seq_len,
        "head_dim": head_dim,
        "rope_theta": rope_theta,
        "runtime_dtype_before_bf16_export": args.runtime_dtype,
        "dtype": "bf16_le",
        "layout": "[position][head_dim]",
        "table_bytes_each": len(cos_payload),
        "total_bytes": len(cos_payload) + len(sin_payload),
        "files": {
            "cos": cos_entry,
            "sin": sin_entry,
        },
        "note": "Sidecar manifest only; the main FPGA SD weight manifest is not modified.",
    }
    manifest_payload = json.dumps(manifest, indent=2, ensure_ascii=False).encode("utf-8")
    write_new_file(args.out_dir / args.manifest_name, manifest_payload, args.overwrite)

    print(f"Wrote RoPE tables to {args.out_dir}")
    print(f"  cos: {args.cos_name} bytes={len(cos_payload)}")
    print(f"  sin: {args.sin_name} bytes={len(sin_payload)}")
    print(f"  manifest: {args.manifest_name}")
    print("Existing model weight files and manifest.json were not modified.")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
