#!/usr/bin/env python3
"""Module 10: attention output projection NumPy reference."""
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
    parser.add_argument("--weights-dir", type=Path, default=Path("layer0_o_proj"))
    parser.add_argument("--out-dir", type=Path, default=Path("out"))
    parser.add_argument("--dump-bin", action="store_true")
    args = parser.parse_args()

    x_raw = np.load(args.trace_dir / "attention_output_projection_input.npy")
    if x_raw.ndim != 3 or x_raw.shape[0] != 1 or x_raw.shape[2] != H:
        raise ValueError(f"unexpected input shape: {x_raw.shape}")
    t = x_raw.shape[1]
    x = x_raw.astype(np.float32).reshape(t, H)

    weight = np.load(args.weights_dir / "o_proj.weight.npy").astype(np.float32)
    if weight.shape != (H, H):
        raise ValueError(f"unexpected weight shape: {weight.shape}")

    y = x @ weight.T
    y_f16 = y.astype(np.float16).reshape(1, t, H)
    args.out_dir.mkdir(parents=True, exist_ok=True)
    np.save(args.out_dir / "attention_output_projection.npy", y_f16)
    np.save(args.out_dir / "attention_module_output.npy", y_f16)

    golden = np.load(args.trace_dir / "attention_output_projection.npy")
    diff = np.abs(y_f16.astype(np.float32) - golden.astype(np.float32))
    ok = bool(np.allclose(y_f16, golden, rtol=1e-2, atol=1e-2))
    print(f"[input] shape={x_raw.shape} dtype={x_raw.dtype}")
    print(f"[weight] shape={weight.shape} dtype={weight.dtype}")
    print(f"[golden] max_abs={float(diff.max()):.6e} "
          f"mean_abs={float(diff.mean()):.6e} -> {'PASS' if ok else 'FAIL'}")

    if args.dump_bin:
        x.tofile(args.out_dir / "x.bin")
        weight.tofile(args.out_dir / "W.bin")
        y.tofile(args.out_dir / "y_ref_fp32.bin")
        (args.out_dir / "dims.txt").write_text(f"{t} {H}\n", encoding="ascii")
        print(f"[bin] wrote fp32 files to {args.out_dir}")

    return 0 if ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
