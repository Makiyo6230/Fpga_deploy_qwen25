#!/usr/bin/env python3
"""Validate the Module 11 backend with deterministic or golden tensors."""

from __future__ import annotations

import argparse
import json
from pathlib import Path

import numpy as np
import torch

from m11_fpga_backend import (
    RawEthernetM11Client,
    local_bf16_residual_add,
    make_m11_backend,
)


HIDDEN_SIZE = 896


def deterministic_inputs(token_count: int) -> tuple[torch.Tensor, torch.Tensor]:
    count = token_count * HIDDEN_SIZE
    index = np.arange(count, dtype=np.int32)
    residual = ((index % 257) - 128).astype(np.float32) * np.float32(0.25)
    attention = ((index % 127) - 63).astype(np.float32) * np.float32(0.125)
    shape = (1, token_count, HIDDEN_SIZE)
    return torch.from_numpy(residual.reshape(shape)), torch.from_numpy(
        attention.reshape(shape)
    )


def golden_inputs(trace_dir: Path) -> tuple[torch.Tensor, torch.Tensor]:
    residual = np.load(trace_dir / "transformer_block_input.npy").astype(np.float32)
    attention = np.load(trace_dir / "attention_module_output.npy").astype(np.float32)
    return torch.from_numpy(residual), torch.from_numpy(attention)


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument(
        "--backend",
        choices=["local-bf16", "raw-ethernet"],
        default="local-bf16",
    )
    parser.add_argument("--host", default="192.168.8.190")
    parser.add_argument("--port", type=int, default=50053)
    parser.add_argument("--timeout", type=float, default=30.0)
    parser.add_argument("--t", type=int, default=2)
    parser.add_argument("--trace-dir", type=Path)
    parser.add_argument("--report-json", type=Path)
    args = parser.parse_args()

    if args.trace_dir:
        residual, attention = golden_inputs(args.trace_dir)
    else:
        residual, attention = deterministic_inputs(args.t)

    backend = make_m11_backend(
        args.backend, host=args.host, port=args.port, timeout=args.timeout
    )
    assert backend is not None
    output = backend(residual, attention)
    expected = local_bf16_residual_add(residual, attention)
    difference = (output.float() - expected.float()).abs()
    mismatch_count = int(
        np.count_nonzero(
            output.detach().numpy().view(np.uint32)
            != expected.detach().numpy().view(np.uint32)
        )
    )

    report = {
        "passed": mismatch_count == 0,
        "backend": args.backend,
        "shape": list(residual.shape),
        "element_count": residual.numel(),
        "mismatch_count": mismatch_count,
        "max_abs": float(difference.max().item()),
        "mean_abs": float(difference.mean().item()),
        "hw_time_us": (
            backend.last_hw_time_us
            if isinstance(backend, RawEthernetM11Client)
            else None
        ),
        "total_time_us": (
            backend.last_total_time_us
            if isinstance(backend, RawEthernetM11Client)
            else None
        ),
        "endpoint": (
            f"{args.host}:{args.port}" if args.backend == "raw-ethernet" else None
        ),
    }
    rendered = json.dumps(report, indent=2)
    print(rendered)
    if args.report_json:
        args.report_json.write_text(rendered + "\n", encoding="utf-8")
    return 0 if report["passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
