"""PS-scheduled Qwen layer-tail backend.

This backend keeps QKV/RoPE/KV/QK on the existing module paths and replaces
the tail of each decoder layer with one RUN_QWEN_LAYER request:
attention_out_proj -> residual add -> post RMSNorm -> SwiGLU MLP -> residual add.
"""

from __future__ import annotations

from dataclasses import dataclass

import numpy as np
import torch

try:
    from .fpga_runtime_client import FpgaRuntimeClient
    from .protocol import (
        FpgaOpcode,
        FpgaStatus,
        make_sd_weight_flags,
        pack_qwen_layer_tail_payload,
        unpack_qwen_layer_tail_response_payload,
    )
except ImportError:
    from fpga_runtime_client import FpgaRuntimeClient
    from protocol import (
        FpgaOpcode,
        FpgaStatus,
        make_sd_weight_flags,
        pack_qwen_layer_tail_payload,
        unpack_qwen_layer_tail_response_payload,
    )


HIDDEN_SIZE = 896
MAX_ROWS = 36


def _float_to_u32_bits(value: float) -> int:
    return int(np.asarray([value], dtype="<f4").view("<u4")[0])


def _float32_to_bf16_uint16(array: np.ndarray) -> np.ndarray:
    values = np.ascontiguousarray(array.astype(np.float32, copy=False))
    bits = values.view(np.uint32)
    lsb = (bits >> 16) & 1
    rounded = bits + np.uint32(0x7FFF) + lsb
    return ((rounded >> 16).astype(np.uint16)).astype("<u2", copy=False)


def _bf16_uint16_to_float32(array: np.ndarray) -> np.ndarray:
    words = np.ascontiguousarray(array.astype(np.uint16, copy=False))
    return (words.astype(np.uint32) << 16).view(np.float32)


def _tensor_to_bf16_le_bytes(tensor: torch.Tensor) -> bytes:
    array = tensor.detach().to(device="cpu", dtype=torch.float32).contiguous().numpy()
    return _float32_to_bf16_uint16(array).reshape(-1).tobytes()


def _bf16_bytes_to_tensor(payload: bytes, shape: tuple[int, ...], device: torch.device, dtype: torch.dtype) -> torch.Tensor:
    words = np.frombuffer(payload, dtype="<u2").copy()
    array = _bf16_uint16_to_float32(words).reshape(shape)
    return torch.from_numpy(array).to(device=device, dtype=dtype)


@dataclass
class FpgaLayerTailSummary:
    calls: int = 0
    total_wire_bytes: int = 0
    last_stage_mask: int = 0


class FpgaLayerTailBackend:
    def __init__(
        self,
        host: str,
        port: int = 50052,
        timeout: float = 120.0,
        hidden_size: int = HIDDEN_SIZE,
        max_rows: int = MAX_ROWS,
        use_sd_weight: bool = True,
    ) -> None:
        if hidden_size != HIDDEN_SIZE:
            raise ValueError(f"layer_tail hidden_size must be {HIDDEN_SIZE}, got {hidden_size}")
        if max_rows < 1 or max_rows > MAX_ROWS:
            raise ValueError(f"layer_tail max_rows must be in 1..{MAX_ROWS}")
        if not use_sd_weight:
            raise ValueError("layer_tail currently requires --fpga-use-sd-weights")
        self.client = FpgaRuntimeClient(host, port, timeout)
        self.hidden_size = hidden_size
        self.max_rows = max_rows
        self.use_sd_weight = use_sd_weight
        self.summary = FpgaLayerTailSummary()

    def __call__(
        self,
        *,
        layer_index: int,
        residual: torch.Tensor,
        context: torch.Tensor,
        eps: float,
    ) -> torch.Tensor:
        if residual.ndim != 3 or residual.shape[0] != 1 or residual.shape[-1] != self.hidden_size:
            raise ValueError(f"layer_tail residual expects [1,T,{self.hidden_size}], got {tuple(residual.shape)}")
        row_count = int(residual.shape[1])
        if row_count <= 0 or row_count > self.max_rows:
            raise ValueError(f"layer_tail row_count must be 1..{self.max_rows}, got {row_count}")
        if context.ndim != 4 or context.shape[0] != 1:
            raise ValueError(f"layer_tail context expects [1,H,T,D], got {tuple(context.shape)}")
        x = context.transpose(1, 2).contiguous().reshape(1, row_count, self.hidden_size)

        residual_payload = _tensor_to_bf16_le_bytes(residual)
        context_payload = _tensor_to_bf16_le_bytes(x)
        payload = pack_qwen_layer_tail_payload(
            layer_id=layer_index,
            row_count=row_count,
            hidden_size=self.hidden_size,
            eps_bits=_float_to_u32_bits(eps),
            residual_payload=residual_payload,
            context_payload=context_payload,
        )
        response = self.client.request(
            FpgaOpcode.RUN_QWEN_LAYER,
            payload,
            flags=make_sd_weight_flags(layer_index),
        )
        if response.status != FpgaStatus.OK:
            message = response.payload.decode("utf-8", errors="replace") if response.payload else response.status.name
            raise RuntimeError(f"FPGA layer_tail failed: {message}")
        parsed = unpack_qwen_layer_tail_response_payload(response.payload)
        if parsed.layer_id != layer_index or parsed.row_count != row_count or parsed.hidden_size != self.hidden_size:
            raise RuntimeError(
                "FPGA layer_tail response metadata mismatch: "
                f"layer={parsed.layer_id}/{layer_index} rows={parsed.row_count}/{row_count} hidden={parsed.hidden_size}"
            )
        self.summary.calls += 1
        self.summary.total_wire_bytes += len(payload) + len(response.payload)
        self.summary.last_stage_mask = parsed.stage_mask
        print(
            "[LayerTail FPGA] "
            f"layer={layer_index} rows={row_count} "
            f"stage_mask=0x{parsed.stage_mask:08x} "
            f"avg_hw_ms={(response.hw_time_us or 0) / 1000.0:.3f} "
            f"avg_total_ms={(response.total_time_us or 0) / 1000.0:.3f}"
        )
        return _bf16_bytes_to_tensor(parsed.output_payload, tuple(residual.shape), residual.device, residual.dtype)

    def summary_dict(self) -> dict[str, object]:
        return {
            **self.summary.__dict__,
            "hidden_size": self.hidden_size,
            "max_rows": self.max_rows,
            "use_sd_weight": self.use_sd_weight,
            "wire_dtype": "bf16_le",
            "stages": [
                "attention_out_proj",
                "attention_residual_add",
                "post_attention_rmsnorm",
                "swiglu_mlp",
                "mlp_residual_add",
            ],
            "transport": self.client.summary(),
        }
