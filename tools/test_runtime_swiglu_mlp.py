#!/usr/bin/env python3
"""Smoke-test RUN_SWIGLU_MLP framing and cached-weight requests."""

from __future__ import annotations

import argparse
import sys
from pathlib import Path

import numpy as np


ROOT = Path(__file__).resolve().parents[1]
ORIN_RUNTIME = ROOT / "orin_runtime"
if str(ORIN_RUNTIME) not in sys.path:
    sys.path.insert(0, str(ORIN_RUNTIME))

from fpga_runtime_client import FpgaRuntimeClient  # noqa: E402
from protocol import (  # noqa: E402
    pack_swiglu_mlp_payload,
    unpack_swiglu_mlp_response_payload,
)


HIDDEN_SIZE = 896
INTERMEDIATE_SIZE = 4864
GATE_WEIGHT_BYTES = INTERMEDIATE_SIZE * HIDDEN_SIZE * 2
UP_WEIGHT_BYTES = GATE_WEIGHT_BYTES
DOWN_WEIGHT_BYTES = HIDDEN_SIZE * INTERMEDIATE_SIZE * 2


def run_request(
    client: FpgaRuntimeClient,
    input_array: np.ndarray,
    *,
    upload_weights: bool,
) -> np.ndarray:
    row_count = int(input_array.shape[0])
    zero_gate = bytes(GATE_WEIGHT_BYTES) if upload_weights else b""
    zero_up = bytes(UP_WEIGHT_BYTES) if upload_weights else b""
    zero_down = bytes(DOWN_WEIGHT_BYTES) if upload_weights else b""
    payload = pack_swiglu_mlp_payload(
        layer_id=0,
        row_count=row_count,
        hidden_size=HIDDEN_SIZE,
        intermediate_size=INTERMEDIATE_SIZE,
        input_payload=np.ascontiguousarray(input_array, dtype="<f2").tobytes(),
        gate_weight_payload=zero_gate,
        up_weight_payload=zero_up,
        down_weight_payload=zero_down,
    )
    response = client.run_swiglu_mlp_raw(payload)
    response_rows, output_payload = unpack_swiglu_mlp_response_payload(response)
    if response_rows != row_count:
        raise RuntimeError(f"row_count mismatch: {response_rows} != {row_count}")
    return np.frombuffer(output_payload, dtype="<f4").copy().reshape(
        row_count, HIDDEN_SIZE
    )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--host", default="127.0.0.1")
    parser.add_argument("--port", type=int, default=50052)
    parser.add_argument("--timeout", type=float, default=120.0)
    args = parser.parse_args()

    client = FpgaRuntimeClient(args.host, args.port, args.timeout)
    first_input = np.linspace(
        -1.0,
        1.0,
        num=2 * HIDDEN_SIZE,
        dtype=np.float32,
    ).reshape(2, HIDDEN_SIZE).astype("<f2")
    second_input = first_input[:1].copy()

    first_output = run_request(client, first_input, upload_weights=True)
    second_output = run_request(client, second_input, upload_weights=False)
    np.testing.assert_array_equal(first_output, first_input.astype("<f4"))
    np.testing.assert_array_equal(second_output, second_input.astype("<f4"))

    print("PASS: RUN_SWIGLU_MLP generic protocol + cached-weight request")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
