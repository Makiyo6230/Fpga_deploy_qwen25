#!/usr/bin/env python3
"""Generate deterministic small QKV fp32 binaries for fast HLS RTL cosim."""

from __future__ import annotations

import argparse
import random
import struct
from pathlib import Path


def write_f32(path: Path, values: list[float]) -> None:
    path.write_bytes(struct.pack(f"<{len(values)}f", *values))


def linear(x: list[float], w: list[float], b: list[float],
           t: int, h: int, out: int) -> list[float]:
    y = [0.0] * (t * out)
    for ti in range(t):
        for oi in range(out):
            acc = 0.0
            for hi in range(h):
                acc += x[ti * h + hi] * w[oi * h + hi]
            y[ti * out + oi] = acc + b[oi]
    return y


def make_values(rng: random.Random, n: int, scale: float) -> list[float]:
    return [rng.uniform(-scale, scale) for _ in range(n)]


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--out-dir", type=Path, default=Path("out_small"))
    parser.add_argument("--T", type=int, default=2)
    parser.add_argument("--H", type=int, default=16)
    parser.add_argument("--Q_OUT", type=int, default=16)
    parser.add_argument("--K_OUT", type=int, default=8)
    parser.add_argument("--V_OUT", type=int, default=8)
    parser.add_argument("--seed", type=int, default=1)
    args = parser.parse_args()

    rng = random.Random(args.seed)
    args.out_dir.mkdir(parents=True, exist_ok=True)

    x = make_values(rng, args.T * args.H, 0.5)
    wq = make_values(rng, args.Q_OUT * args.H, 0.1)
    wk = make_values(rng, args.K_OUT * args.H, 0.1)
    wv = make_values(rng, args.V_OUT * args.H, 0.1)
    bq = make_values(rng, args.Q_OUT, 0.01)
    bk = make_values(rng, args.K_OUT, 0.01)
    bv = make_values(rng, args.V_OUT, 0.01)

    q = linear(x, wq, bq, args.T, args.H, args.Q_OUT)
    k = linear(x, wk, bk, args.T, args.H, args.K_OUT)
    v = linear(x, wv, bv, args.T, args.H, args.V_OUT)

    write_f32(args.out_dir / "x.bin", x)
    write_f32(args.out_dir / "Wq.bin", wq)
    write_f32(args.out_dir / "bq.bin", bq)
    write_f32(args.out_dir / "Wk.bin", wk)
    write_f32(args.out_dir / "bk.bin", bk)
    write_f32(args.out_dir / "Wv.bin", wv)
    write_f32(args.out_dir / "bv.bin", bv)
    write_f32(args.out_dir / "q_ref_fp32.bin", q)
    write_f32(args.out_dir / "k_ref_fp32.bin", k)
    write_f32(args.out_dir / "v_ref_fp32.bin", v)

    dims = f"{args.T} {args.H} {args.Q_OUT} {args.K_OUT} {args.V_OUT}\n"
    (args.out_dir / "dims.txt").write_text(dims)
    print(f"[small] wrote {args.out_dir} with dims: {dims.strip()}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
