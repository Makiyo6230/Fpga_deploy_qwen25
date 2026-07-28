#!/usr/bin/env python3
"""Module 4: Q/K/V Linear projection — Python/numpy reference.

Math (Qwen2 attention, with bias on q/k/v):
    q = x @ Wq^T + bq      x:[T,H]  Wq:[A*D,H]  ->  q:[T,A*D]
    k = x @ Wk^T + bk                Wk:[K*D,H]  ->  k:[T,K*D]
    v = x @ Wv^T + bv                Wv:[K*D,H]  ->  v:[T,K*D]

For Qwen2.5-0.5B: H=896, A=14, K=2, D=64 -> q:896, k:128, v:128.

Two weight sources:
  --weights-dir DIR : load real q/k/v_proj weight/bias .npy (aligns to golden)
  (default)         : deterministic placeholder weights (pipeline dry-run only,
                      will NOT match golden — just proves shapes/flow)

Also dumps flat .bin files (fp32 x, weights, bias, and fp32 golden-shaped
outputs) so the C++ reference can read the exact same numbers.
"""
from __future__ import annotations

import argparse
from pathlib import Path

import numpy as np

# Qwen2.5-0.5B-Instruct shape
H = 896       # hidden_size
A = 14        # num_attention_heads
K = 2         # num_key_value_heads
D = 64        # head_dim
Q_OUT = A * D  # 896
K_OUT = K * D  # 128
V_OUT = K * D  # 128


def load_weights(weights_dir: Path | None):
    """Return (Wq,bq,Wk,bk,Wv,bv) as float32.

    Weight shape convention matches PyTorch nn.Linear: W:[out, H], b:[out].
    """
    if weights_dir is not None:
        def ld(name, shape):
            a = np.load(weights_dir / name).astype(np.float32)
            assert a.shape == shape, f"{name}: {a.shape} != {shape}"
            return a
        Wq = ld("q_proj.weight.npy", (Q_OUT, H))
        bq = ld("q_proj.bias.npy",   (Q_OUT,))
        Wk = ld("k_proj.weight.npy", (K_OUT, H))
        bk = ld("k_proj.bias.npy",   (K_OUT,))
        Wv = ld("v_proj.weight.npy", (V_OUT, H))
        bv = ld("v_proj.bias.npy",   (V_OUT,))
        print(f"[weights] loaded real weights from {weights_dir}")
        return Wq, bq, Wk, bk, Wv, bv

    # Placeholder: deterministic, small magnitude. Flow-only, not golden-matching.
    rng = np.random.default_rng(0)
    scale = 0.02
    Wq = (rng.standard_normal((Q_OUT, H)) * scale).astype(np.float32)
    bq = np.zeros(Q_OUT, np.float32)
    Wk = (rng.standard_normal((K_OUT, H)) * scale).astype(np.float32)
    bk = np.zeros(K_OUT, np.float32)
    Wv = (rng.standard_normal((V_OUT, H)) * scale).astype(np.float32)
    bv = np.zeros(V_OUT, np.float32)
    print("[weights] using PLACEHOLDER random weights (won't match golden)")
    return Wq, bq, Wk, bk, Wv, bv


def linear_fp32_acc(x_f32, W_f32, b_f32):
    """y = x @ W^T + b, fp32 accumulate. x:[T,H] W:[out,H] -> y:[T,out]."""
    y = x_f32 @ W_f32.T
    y += b_f32[None, :]
    return y


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument(
        "--trace-dir",
        type=Path,
        default=Path(
            "../qwen25_0p5b_instruct_full_generation_trace/"
            "00_prefill_full_prompt/layer_00_transformer_block"
        ),
        help="dir holding attention_input_after_rmsnorm.npy and golden *_projection.npy",
    )
    p.add_argument("--weights-dir", type=Path, default=None,
                   help="dir with q/k/v_proj.weight/bias .npy (omit -> placeholder)")
    p.add_argument("--out-dir", type=Path, default=Path("out"))
    p.add_argument("--dump-bin", action="store_true",
                   help="also dump fp32 .bin for the C++ reference")
    args = p.parse_args()

    args.out_dir.mkdir(parents=True, exist_ok=True)

    # Input: [1, T, H] fp16 -> [T, H] fp32
    x = np.load(args.trace_dir / "attention_input_after_rmsnorm.npy")
    assert x.ndim == 3 and x.shape[0] == 1 and x.shape[2] == H, x.shape
    T = x.shape[1]
    x_f32 = x.astype(np.float32).reshape(T, H)
    print(f"[input] x shape=(1,{T},{H}) dtype={x.dtype}")

    Wq, bq, Wk, bk, Wv, bv = load_weights(args.weights_dir)

    q = linear_fp32_acc(x_f32, Wq, bq)  # [T, 896]
    k = linear_fp32_acc(x_f32, Wk, bk)  # [T, 128]
    v = linear_fp32_acc(x_f32, Wv, bv)  # [T, 128]

    # Save fp16 outputs shaped like golden [1, T, out]
    def save(name, arr):
        out = arr.astype(np.float16).reshape(1, T, arr.shape[1])
        np.save(args.out_dir / name, out)
        print(f"[out] {name} shape={out.shape} dtype={out.dtype}")
    save("attention_q_projection.npy", q)
    save("attention_k_projection.npy", k)
    save("attention_v_projection.npy", v)

    if args.dump_bin:
        # Raw fp32 little-endian, row-major, for the C++ reference to consume.
        (args.out_dir / "x.bin").write_bytes(x_f32.tobytes())
        (args.out_dir / "Wq.bin").write_bytes(Wq.tobytes())
        (args.out_dir / "bq.bin").write_bytes(bq.tobytes())
        (args.out_dir / "Wk.bin").write_bytes(Wk.tobytes())
        (args.out_dir / "bk.bin").write_bytes(bk.tobytes())
        (args.out_dir / "Wv.bin").write_bytes(Wv.tobytes())
        (args.out_dir / "bv.bin").write_bytes(bv.tobytes())
        meta = f"{T} {H} {Q_OUT} {K_OUT} {V_OUT}\n"
        (args.out_dir / "dims.txt").write_text(meta)
        # Also dump python fp32 result for a tight py-vs-cpp check
        q.tofile(args.out_dir / "q_ref_fp32.bin")
        k.tofile(args.out_dir / "k_ref_fp32.bin")
        v.tofile(args.out_dir / "v_ref_fp32.bin")
        print(f"[bin] dumped fp32 bins + dims.txt to {args.out_dir}")

    # If golden exists, compare directly.
    for name in ("attention_q_projection.npy",
                 "attention_k_projection.npy",
                 "attention_v_projection.npy"):
        gp = args.trace_dir / name
        if gp.exists():
            g = np.load(gp).astype(np.float32)
            c = np.load(args.out_dir / name).astype(np.float32)
            if g.shape == c.shape:
                md = float(np.abs(g - c).max())
                print(f"[cmp] {name}: max_abs_diff={md:.6g}")

    return 0


if __name__ == "__main__":
    raise SystemExit(main())
