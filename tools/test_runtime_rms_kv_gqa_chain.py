#!/usr/bin/env python3
"""Smoke test RMSNorm + KV/GQA on one generic OFQWNRQ1 runtime server."""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

import torch

REPO_ROOT = Path(__file__).resolve().parents[1]
if str(REPO_ROOT) not in sys.path:
    sys.path.insert(0, str(REPO_ROOT))

from orin_runtime.kv_gqa_backend import FpgaKvGqaClient  # noqa: E402
from orin_runtime.rmsnorm_backend import FpgaRMSNormBackend, bf16_uint16_to_float32, float32_to_bf16_uint16  # noqa: E402


def expected_repeat(kv: torch.Tensor) -> torch.Tensor:
    repeated = kv.repeat_interleave(7, dim=1).cpu().numpy()
    rounded = bf16_uint16_to_float32(float32_to_bf16_uint16(repeated)).reshape(repeated.shape).copy()
    return torch.from_numpy(rounded)


def assert_exact(name: str, actual: torch.Tensor | None, expected: torch.Tensor) -> None:
    if actual is None:
        raise AssertionError(f"{name} was not returned by FPGA")
    if actual.shape != expected.shape:
        raise AssertionError(f"{name} shape {tuple(actual.shape)} != {tuple(expected.shape)}")
    max_error = (actual - expected).abs().max().item()
    if max_error != 0.0:
        raise AssertionError(f"{name} mismatch, max_abs_error={max_error}")


def main() -> None:
    parser = argparse.ArgumentParser(description="Test RMSNorm and KV/GQA on one generic runtime endpoint.")
    parser.add_argument("--host", required=True)
    parser.add_argument("--port", type=int, default=50052)
    parser.add_argument("--timeout", type=float, default=30.0)
    parser.add_argument("--layer", type=int, default=3)
    args = parser.parse_args()

    torch.manual_seed(20260724)
    rms = FpgaRMSNormBackend(args.host, args.port, args.timeout, protocol="generic")
    kv = FpgaKvGqaClient(args.host, args.port, args.timeout, protocol="generic")
    rms.client.ping()

    hidden = torch.randn(1, 896, dtype=torch.float32)
    weight = torch.ones(896, dtype=torch.float32)
    rms_out = rms(hidden, weight, eps=1.0e-6)
    if tuple(rms_out.shape) != (1, 896):
        raise AssertionError(f"RMSNorm output shape {tuple(rms_out.shape)} != (1, 896)")

    k0 = torch.randn(1, 2, 1, 64, dtype=torch.float32)
    v0 = torch.randn(1, 2, 1, 64, dtype=torch.float32)
    cache_len = kv.update(k0, v0, args.layer, start_pos=0, reset_session=True, debug_repeat=True)
    if cache_len != 1:
        raise AssertionError(f"first cache_len={cache_len}, expected 1")
    assert_exact("first K repeat", kv.last_repeated_key, expected_repeat(k0))
    assert_exact("first V repeat", kv.last_repeated_value, expected_repeat(v0))

    k1 = torch.randn(1, 2, 1, 64, dtype=torch.float32)
    v1 = torch.randn(1, 2, 1, 64, dtype=torch.float32)
    cache_len = kv.update(k1, v1, args.layer, start_pos=1, debug_repeat=True)
    if cache_len != 2:
        raise AssertionError(f"second cache_len={cache_len}, expected 2")
    assert_exact("append K repeat", kv.last_repeated_key, expected_repeat(torch.cat([k0, k1], dim=2)))
    assert_exact("append V repeat", kv.last_repeated_value, expected_repeat(torch.cat([v0, v1], dim=2)))

    print("PASS: generic runtime handled RMSNorm + KV/GQA on one endpoint")
    print(f"rms_hw_us={rms.client.last_hw_time_us} kv_hw_us={kv.last_hw_time_us}")


if __name__ == "__main__":
    main()
