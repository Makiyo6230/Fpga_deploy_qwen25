#!/usr/bin/env python3
"""Reusable .npy comparison tool for FPGA module verification.

Compares two .npy tensors (golden vs candidate) and reports shape,
max/mean abs diff, cosine similarity and an allclose verdict.

Usage:
    python compare_npy.py golden.npy candidate.npy
    python compare_npy.py golden.npy candidate.npy --rtol 1e-2 --atol 1e-2
"""
from __future__ import annotations

import argparse
import sys
from pathlib import Path

import numpy as np


def compare_tensor(
    golden_path: Path,
    cand_path: Path,
    rtol: float = 1e-2,
    atol: float = 1e-2,
) -> bool:
    golden = np.load(golden_path)
    cand = np.load(cand_path)

    print(f"golden: {golden_path}")
    print(f"cand:   {cand_path}")
    print(f"golden shape/dtype: {golden.shape} {golden.dtype}")
    print(f"cand   shape/dtype: {cand.shape} {cand.dtype}")

    if golden.shape != cand.shape:
        print(f"SHAPE MISMATCH: {golden.shape} vs {cand.shape}")
        return False

    g32 = golden.astype(np.float32).ravel()
    c32 = cand.astype(np.float32).ravel()
    diff = np.abs(c32 - g32)

    max_abs = float(diff.max())
    mean_abs = float(diff.mean())
    # relative error against golden magnitude (guard tiny values)
    denom_mag = np.maximum(np.abs(g32), 1e-6)
    max_rel = float((diff / denom_mag).max())

    denom = np.linalg.norm(g32) * np.linalg.norm(c32)
    cosine = float(np.dot(g32, c32) / denom) if denom != 0 else 1.0

    ok = np.allclose(c32, g32, rtol=rtol, atol=atol)

    print(f"max_abs:  {max_abs:.6g}")
    print(f"mean_abs: {mean_abs:.6g}")
    print(f"max_rel:  {max_rel:.6g}")
    print(f"cosine:   {cosine:.8f}")
    print(f"allclose(rtol={rtol}, atol={atol}): {ok}")
    return ok


def main() -> int:
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument("golden", type=Path)
    p.add_argument("candidate", type=Path)
    p.add_argument("--rtol", type=float, default=1e-2)
    p.add_argument("--atol", type=float, default=1e-2)
    args = p.parse_args()

    ok = compare_tensor(args.golden, args.candidate, args.rtol, args.atol)
    print("RESULT:", "PASS" if ok else "FAIL")
    return 0 if ok else 1


if __name__ == "__main__":
    sys.exit(main())
