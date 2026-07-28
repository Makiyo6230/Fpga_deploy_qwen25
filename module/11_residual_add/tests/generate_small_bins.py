#!/usr/bin/env python3
"""Generate deterministic reduced residual-add HLS test vectors."""
from pathlib import Path

import numpy as np


def main() -> None:
    out = Path("out_small")
    out.mkdir(parents=True, exist_ok=True)
    rng = np.random.default_rng(11)
    t, h = 2, 16
    residual = rng.standard_normal((t, h)).astype(np.float32)
    attention = (rng.standard_normal((t, h)) * 0.25).astype(np.float32)
    output = residual + attention
    residual.tofile(out / "residual.bin")
    attention.tofile(out / "attention.bin")
    output.tofile(out / "y_ref_fp32.bin")
    (out / "dims.txt").write_text(f"{t} {h}\n", encoding="ascii")
    print(f"[small] T={t} H={h} -> {out}")


if __name__ == "__main__":
    main()
