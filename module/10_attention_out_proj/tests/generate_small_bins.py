#!/usr/bin/env python3
"""Generate deterministic reduced output-projection HLS test vectors."""
from pathlib import Path

import numpy as np


def main() -> None:
    out = Path("out_small")
    out.mkdir(parents=True, exist_ok=True)
    rng = np.random.default_rng(10)
    t, h = 2, 16
    x = (rng.standard_normal((t, h)) * 0.25).astype(np.float32)
    weight = (rng.standard_normal((h, h)) * 0.1).astype(np.float32)
    y = x @ weight.T
    x.tofile(out / "x.bin")
    weight.tofile(out / "W.bin")
    y.astype(np.float32).tofile(out / "y_ref_fp32.bin")
    (out / "dims.txt").write_text(f"{t} {h}\n", encoding="ascii")
    print(f"[small] T={t} H={h} -> {out}")


if __name__ == "__main__":
    main()
