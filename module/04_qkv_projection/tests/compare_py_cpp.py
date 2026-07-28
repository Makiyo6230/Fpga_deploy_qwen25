#!/usr/bin/env python3
"""Compare C++ reference fp32 output against Python fp32 reference.

Reads flat fp32 .bin pairs produced by qkv_reference.py (--dump-bin) and
qkv_reference.cpp, and reports max/mean abs diff per tensor.
"""
from __future__ import annotations

from pathlib import Path

import numpy as np


def main() -> int:
    out = Path("out")
    T, H, QO, KO, VO = (int(x) for x in (out / "dims.txt").read_text().split())
    specs = [
        ("q", "q_ref_fp32.bin", "q_cpp_fp32.bin", T * QO),
        ("k", "k_ref_fp32.bin", "k_cpp_fp32.bin", T * KO),
        ("v", "v_ref_fp32.bin", "v_cpp_fp32.bin", T * VO),
    ]
    all_ok = True
    for name, pyf, cppf, n in specs:
        py = np.fromfile(out / pyf, dtype=np.float32, count=n)
        cpp = np.fromfile(out / cppf, dtype=np.float32, count=n)
        diff = np.abs(py - cpp)
        max_abs, mean_abs = float(diff.max()), float(diff.mean())
        ok = max_abs < 1e-3  # pure fp32 both sides -> should be ~0
        all_ok &= ok
        print(f"[{name}] max_abs={max_abs:.3e} mean_abs={mean_abs:.3e} "
              f"-> {'PASS' if ok else 'FAIL'}")
    print("RESULT:", "PASS" if all_ok else "FAIL")
    return 0 if all_ok else 1


if __name__ == "__main__":
    raise SystemExit(main())
