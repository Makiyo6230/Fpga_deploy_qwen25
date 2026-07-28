#!/usr/bin/env python3
"""Module 11: attention residual add NumPy reference."""
from __future__ import annotations

import argparse
from pathlib import Path

import numpy as np

H = 896


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--trace-dir",
        type=Path,
        default=Path(
            "../qwen25_0p5b_instruct_full_generation_trace/"
            "00_prefill_full_prompt/layer_00_transformer_block"
        ),
    )
    parser.add_argument("--out-dir", type=Path, default=Path("out"))
    parser.add_argument("--dump-bin", action="store_true")
    args = parser.parse_args()

    residual_raw = np.load(args.trace_dir / "transformer_block_input.npy")
    attention_raw = np.load(args.trace_dir / "attention_module_output.npy")
    if residual_raw.shape != attention_raw.shape:
        raise ValueError(f"shape mismatch: {residual_raw.shape} vs {attention_raw.shape}")
    if residual_raw.ndim != 3 or residual_raw.shape[0] != 1 or residual_raw.shape[2] != H:
        raise ValueError(f"unexpected shape: {residual_raw.shape}")

    t = residual_raw.shape[1]
    residual = residual_raw.astype(np.float32).reshape(t, H)
    attention = attention_raw.astype(np.float32).reshape(t, H)
    output = residual + attention
    output_f16 = output.astype(np.float16).reshape(1, t, H)

    args.out_dir.mkdir(parents=True, exist_ok=True)
    np.save(args.out_dir / "attention_residual_add_output.npy", output_f16)
    golden = np.load(args.trace_dir / "attention_residual_add_output.npy")
    diff = np.abs(output_f16.astype(np.float32) - golden.astype(np.float32))
    ok = bool(np.allclose(output_f16, golden, rtol=1e-2, atol=1e-2))
    print(f"[input] shape={residual_raw.shape} dtype={residual_raw.dtype}")
    print(f"[golden] max_abs={float(diff.max()):.6e} "
          f"mean_abs={float(diff.mean()):.6e} -> {'PASS' if ok else 'FAIL'}")

    if args.dump_bin:
        residual.tofile(args.out_dir / "residual.bin")
        attention.tofile(args.out_dir / "attention.bin")
        output.tofile(args.out_dir / "y_ref_fp32.bin")
        (args.out_dir / "dims.txt").write_text(f"{t} {H}\n", encoding="ascii")
        print(f"[bin] wrote fp32 files to {args.out_dir}")
    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
