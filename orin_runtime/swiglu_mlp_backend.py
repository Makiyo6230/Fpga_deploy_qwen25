"""Generic-runtime backend for the fixed-tile Qwen2.5 SwiGLU MLP IP."""

from __future__ import annotations

from typing import Optional

import numpy as np
import torch

try:
    from .fpga_runtime_client import FpgaRuntimeClient
    from .protocol import (
        make_sd_weight_flags,
        pack_swiglu_mlp_payload,
        unpack_swiglu_mlp_response_payload,
    )
except ImportError:
    from fpga_runtime_client import FpgaRuntimeClient
    from protocol import (
        make_sd_weight_flags,
        pack_swiglu_mlp_payload,
        unpack_swiglu_mlp_response_payload,
    )


HIDDEN_SIZE = 896
INTERMEDIATE_SIZE = 4864
MAX_ROWS = 36
GATE_WEIGHT_BYTES = INTERMEDIATE_SIZE * HIDDEN_SIZE * 2
UP_WEIGHT_BYTES = INTERMEDIATE_SIZE * HIDDEN_SIZE * 2
DOWN_WEIGHT_BYTES = HIDDEN_SIZE * INTERMEDIATE_SIZE * 2


def _parse_layer_spec(spec: str) -> set[int] | None:
    normalized = spec.strip().lower()
    if normalized == "all":
        return None
    if not normalized:
        raise ValueError(
            "--fpga-swiglu-mlp-layers must be 'all' or a comma-separated list"
        )
    layers = {int(part.strip()) for part in normalized.split(",")}
    if any(layer < 0 for layer in layers):
        raise ValueError("SwiGLU MLP layer indices must be non-negative")
    return layers


def _tensor_to_fp16_bytes(tensor: torch.Tensor) -> bytes:
    array = (
        tensor.detach()
        .to(device="cpu", dtype=torch.float16)
        .contiguous()
        .numpy()
    )
    return np.ascontiguousarray(array, dtype="<f2").tobytes()


class FpgaSwiGLUMLPBackend:
    """Replace selected bias-free Qwen SwiGLU MLP calls with the PL IP.

    The HLS implementation always executes a 36-row tile. The PS wrapper
    zero-pads shorter requests and returns only the requested rows. Longer
    Orin tensors are split into independent tiles. Weights are uploaded only
    when the selected layer changes and remain cached in PS DDR.
    """

    def __init__(
        self,
        host: str,
        port: int = 50052,
        timeout: float = 120.0,
        fpga_layers: str = "0",
        max_rows: int = MAX_ROWS,
        use_sd_weight: bool = False,
    ) -> None:
        if max_rows < 1 or max_rows > MAX_ROWS:
            raise ValueError(f"SwiGLU MLP max_rows must be in 1..{MAX_ROWS}")
        self.client = FpgaRuntimeClient(host, port, timeout)
        self.fpga_layers = _parse_layer_spec(fpga_layers)
        self.max_rows = max_rows
        self.use_sd_weight = use_sd_weight
        self.cached_layer: int | None = None
        self.fpga_calls = 0
        self.fallback_calls = 0
        self.weight_uploads = 0

    def _layer_is_selected(self, layer_index: int | None) -> bool:
        if layer_index is None:
            return False
        return self.fpga_layers is None or layer_index in self.fpga_layers

    def _exchange(
        self,
        *,
        layer_index: int,
        input_payload: bytes,
        row_count: int,
        gate_payload: bytes,
        up_payload: bytes,
        down_payload: bytes,
        use_sd_weight: bool = False,
    ) -> np.ndarray:
        payload = pack_swiglu_mlp_payload(
            layer_id=layer_index,
            row_count=row_count,
            hidden_size=HIDDEN_SIZE,
            intermediate_size=INTERMEDIATE_SIZE,
            input_payload=input_payload,
            gate_weight_payload=gate_payload,
            up_weight_payload=up_payload,
            down_weight_payload=down_payload,
        )
        flags = make_sd_weight_flags(layer_index) if use_sd_weight else 0
        response_payload = self.client.request(
            self.client.__class__.__module__ and __import__(
                "orin_runtime.protocol", fromlist=["FpgaOpcode"]
            ).FpgaOpcode.RUN_SWIGLU_MLP,
            payload,
            flags=flags,
        )
        if response_payload.status.name != "OK":
            message = (
                response_payload.payload.decode("utf-8", errors="replace")
                if response_payload.payload
                else response_payload.status.name
            )
            raise RuntimeError(f"FPGA SwiGLU MLP failed: {message}")
        response_rows, output_payload = unpack_swiglu_mlp_response_payload(
            response_payload.payload
        )
        if response_rows != row_count:
            raise RuntimeError(
                f"SwiGLU MLP row_count mismatch: {response_rows} != {row_count}"
            )
        expected_output_bytes = row_count * HIDDEN_SIZE * 4
        if len(output_payload) != expected_output_bytes:
            raise RuntimeError(
                "SwiGLU MLP output byte count mismatch: "
                f"{len(output_payload)} != {expected_output_bytes}"
            )
        return np.frombuffer(output_payload, dtype="<f4").copy().reshape(
            row_count, HIDDEN_SIZE
        )

    def __call__(
        self,
        hidden_states: torch.Tensor,
        gate_weight: torch.Tensor,
        up_weight: torch.Tensor,
        down_weight: torch.Tensor,
        layer_index: Optional[int],
    ) -> torch.Tensor | None:
        if not self._layer_is_selected(layer_index):
            self.fallback_calls += 1
            return None
        assert layer_index is not None

        hidden_shape = tuple(int(dim) for dim in hidden_states.shape)
        if len(hidden_shape) != 3 or hidden_shape[0] != 1:
            self.fallback_calls += 1
            return None
        if hidden_shape[-1] != HIDDEN_SIZE:
            raise ValueError(
                f"SwiGLU MLP hidden size {hidden_shape[-1]} != {HIDDEN_SIZE}"
            )
        if tuple(gate_weight.shape) != (INTERMEDIATE_SIZE, HIDDEN_SIZE):
            raise ValueError(f"unexpected gate weight shape: {gate_weight.shape}")
        if tuple(up_weight.shape) != (INTERMEDIATE_SIZE, HIDDEN_SIZE):
            raise ValueError(f"unexpected up weight shape: {up_weight.shape}")
        if tuple(down_weight.shape) != (HIDDEN_SIZE, INTERMEDIATE_SIZE):
            raise ValueError(f"unexpected down weight shape: {down_weight.shape}")

        token_count = hidden_shape[1]
        if token_count < 1:
            raise ValueError("SwiGLU MLP token_count must be positive")

        hidden_fp16 = (
            hidden_states.detach()
            .to(device="cpu", dtype=torch.float16)
            .contiguous()
            .numpy()
            .reshape(token_count, HIDDEN_SIZE)
        )
        upload_weights = self.cached_layer != layer_index and not self.use_sd_weight
        gate_payload = _tensor_to_fp16_bytes(gate_weight) if upload_weights else b""
        up_payload = _tensor_to_fp16_bytes(up_weight) if upload_weights else b""
        down_payload = _tensor_to_fp16_bytes(down_weight) if upload_weights else b""
        if upload_weights:
            expected_sizes = (
                (len(gate_payload), GATE_WEIGHT_BYTES, "gate"),
                (len(up_payload), UP_WEIGHT_BYTES, "up"),
                (len(down_payload), DOWN_WEIGHT_BYTES, "down"),
            )
            for actual, expected, name in expected_sizes:
                if actual != expected:
                    raise RuntimeError(
                        f"{name} weight serialization size {actual} != {expected}"
                    )

        output_tiles: list[np.ndarray] = []
        uploaded_this_call = False
        for start in range(0, token_count, self.max_rows):
            stop = min(start + self.max_rows, token_count)
            tile = np.ascontiguousarray(hidden_fp16[start:stop], dtype="<f2")
            rows = stop - start
            try:
                use_sd_for_tile = self.use_sd_weight and self.cached_layer != layer_index
                output = self._exchange(
                    layer_index=layer_index,
                    input_payload=tile.tobytes(),
                    row_count=rows,
                    gate_payload=gate_payload,
                    up_payload=up_payload,
                    down_payload=down_payload,
                    use_sd_weight=use_sd_for_tile,
                )
            except RuntimeError:
                if self.use_sd_weight:
                    raise
                if gate_payload:
                    raise
                gate_payload = _tensor_to_fp16_bytes(gate_weight)
                up_payload = _tensor_to_fp16_bytes(up_weight)
                down_payload = _tensor_to_fp16_bytes(down_weight)
                output = self._exchange(
                    layer_index=layer_index,
                    input_payload=tile.tobytes(),
                    row_count=rows,
                    gate_payload=gate_payload,
                    up_payload=up_payload,
                    down_payload=down_payload,
                    use_sd_weight=False,
                )

            output_tiles.append(output)
            if self.use_sd_weight and self.cached_layer != layer_index:
                self.cached_layer = layer_index
            if gate_payload:
                self.cached_layer = layer_index
                self.weight_uploads += 1
                uploaded_this_call = True
                gate_payload = b""
                up_payload = b""
                down_payload = b""

        output_np = np.concatenate(output_tiles, axis=0).reshape(hidden_shape)
        output_tensor = torch.from_numpy(output_np).to(
            device=hidden_states.device,
            dtype=hidden_states.dtype,
        )
        self.fpga_calls += 1
        print(
            f"[SwiGLU MLP FPGA] layer={layer_index} tokens={token_count} "
            f"tiles={len(output_tiles)} avg_total_ms={(self.client.last_total_time_us or 0) / 1000.0:.3f} "
            f"weights={'uploaded' if uploaded_this_call else 'cached'}"
        )
        return output_tensor

    def summary(self) -> dict[str, object]:
        return {
            "fpga_calls": self.fpga_calls,
            "fallback_calls": self.fallback_calls,
            "weight_uploads": self.weight_uploads,
            "cached_layer": self.cached_layer,
            "max_rows": self.max_rows,
            "use_sd_weight": self.use_sd_weight,
            "wire_input_dtype": "fp16_le",
            "wire_output_dtype": "fp32_le",
            "transport": self.client.summary(),
        }
