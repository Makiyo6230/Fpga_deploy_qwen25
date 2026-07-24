#!/usr/bin/env python3
from __future__ import annotations

import socket
import subprocess
import sys
import time
from pathlib import Path

import numpy as np
import torch

REPO_ROOT = Path(__file__).resolve().parents[1]
if str(REPO_ROOT) not in sys.path:
    sys.path.insert(0, str(REPO_ROOT))

from orin_runtime.rmsnorm_backend import (  # noqa: E402
    FpgaRMSNormBackend,
    bf16_uint16_to_float32,
    float32_to_bf16_uint16,
)
from tools.qwen_runtime_rpc_server import rmsnorm_numpy  # noqa: E402


def free_port() -> int:
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as sock:
        sock.bind(("127.0.0.1", 0))
        return int(sock.getsockname()[1])


def wait_for_port(port: int, timeout_seconds: float = 5.0) -> None:
    deadline = time.time() + timeout_seconds
    while time.time() < deadline:
        try:
            with socket.create_connection(("127.0.0.1", port), timeout=0.2):
                return
        except OSError:
            time.sleep(0.05)
    raise RuntimeError(f"mock runtime server did not open port {port}")


def expected_rmsnorm(hidden: torch.Tensor, weight: torch.Tensor, eps: float) -> np.ndarray:
    hidden_np = hidden.detach().cpu().to(torch.float32).contiguous().numpy()
    weight_np = weight.detach().cpu().to(torch.float32).contiguous().numpy()
    hidden_size = hidden_np.shape[-1]
    row_count = int(hidden_np.size // hidden_size)
    output_words = rmsnorm_numpy(
        float32_to_bf16_uint16(hidden_np).reshape(-1),
        float32_to_bf16_uint16(weight_np).reshape(-1),
        row_count,
        hidden_size,
        eps,
    )
    return bf16_uint16_to_float32(output_words).reshape(hidden_np.shape)


def assert_rows(backend: FpgaRMSNormBackend, rows: int) -> None:
    hidden_size = 896
    eps = 1.0e-6
    generator = torch.Generator().manual_seed(rows)
    hidden = torch.randn((1, rows, hidden_size), generator=generator, dtype=torch.float32)
    weight = torch.randn((hidden_size,), generator=generator, dtype=torch.float32)
    actual = backend(hidden, weight, eps).detach().cpu().to(torch.float32).numpy()
    expected = expected_rmsnorm(hidden, weight, eps)
    if not np.array_equal(float32_to_bf16_uint16(actual), float32_to_bf16_uint16(expected)):
        max_abs = float(np.max(np.abs(actual - expected)))
        raise AssertionError(f"row_count={rows} output mismatch, max_abs={max_abs}")
    print(f"ok row_count={rows}")


def main() -> None:
    port = free_port()
    server = subprocess.Popen(
        [
            sys.executable,
            str(REPO_ROOT / "tools" / "qwen_runtime_rpc_server.py"),
            "--host",
            "127.0.0.1",
            "--port",
            str(port),
        ],
        cwd=str(REPO_ROOT),
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
    )
    try:
        wait_for_port(port)
        backend = FpgaRMSNormBackend("127.0.0.1", port=port, timeout=5.0, protocol="generic", max_rows=36)
        backend.client.ping()
        for rows in (1, 2, 36):
            assert_rows(backend, rows)
        try:
            hidden = torch.zeros((1, 37, 896), dtype=torch.float32)
            weight = torch.ones((896,), dtype=torch.float32)
            backend(hidden, weight, 1.0e-6)
        except ValueError as exc:
            if "row_count 37" not in str(exc):
                raise
            print("ok row_count=37 rejected")
        else:
            raise AssertionError("row_count=37 should be rejected while max_rows=36")
    finally:
        server.terminate()
        try:
            server.wait(timeout=5.0)
        except subprocess.TimeoutExpired:
            server.kill()
            server.wait(timeout=5.0)


if __name__ == "__main__":
    main()
