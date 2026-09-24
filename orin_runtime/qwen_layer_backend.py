"""PS-scheduled full Qwen decoder-layer backend.

This backend drives the RUN_QWEN_FULL_LAYER full-layer payload. The board keeps
inter-layer hidden states in ping-pong DDR buffers and keeps K/V on the board,
so Orin only uploads the layer-stack input and downloads the final layer output.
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
        QWEN_LAYER_FULL_FLAG_CAUSAL,
        QWEN_LAYER_FULL_FLAG_LOAD_HIDDEN,
        QWEN_LAYER_FULL_FLAG_RESET_KV,
        QWEN_LAYER_FULL_FLAG_RETURN_HIDDEN,
        QWEN_LAYER_FULL_STAGE_ALL,
        make_sd_weight_flags,
        pack_qwen_layer_full_payload,
        unpack_qwen_layer_full_response_payload,
    )
    from .rmsnorm_backend import float32_to_bf16_uint16, bf16_uint16_to_float32
except ImportError:
    from fpga_runtime_client import FpgaRuntimeClient
    from protocol import (
        FpgaOpcode,
        FpgaStatus,
        QWEN_LAYER_FULL_FLAG_CAUSAL,
        QWEN_LAYER_FULL_FLAG_LOAD_HIDDEN,
        QWEN_LAYER_FULL_FLAG_RESET_KV,
        QWEN_LAYER_FULL_FLAG_RETURN_HIDDEN,
        QWEN_LAYER_FULL_STAGE_ALL,
        make_sd_weight_flags,
        pack_qwen_layer_full_payload,
        unpack_qwen_layer_full_response_payload,
    )
    from rmsnorm_backend import float32_to_bf16_uint16, bf16_uint16_to_float32


HIDDEN_SIZE = 896
NUM_HEADS = 14
NUM_KV_HEADS = 2
HEAD_DIM = 64
MAX_ROWS = 36
MAX_CACHE_LEN = 2048


def _float_to_u32_bits(value: float) -> int:
    return int(np.asarray([value], dtype="<f4").view("<u4")[0])


def _tensor_to_bf16_le_bytes(tensor: torch.Tensor) -> bytes:
    array = tensor.detach().to(device="cpu", dtype=torch.float32).contiguous().numpy()
    return float32_to_bf16_uint16(array).reshape(-1).astype("<u2", copy=False).tobytes()


def _bf16_bytes_to_tensor(payload: bytes, shape: tuple[int, ...], device: torch.device, dtype: torch.dtype) -> torch.Tensor:
    words = np.frombuffer(payload, dtype="<u2").copy()
    array = bf16_uint16_to_float32(words).reshape(shape)
    return torch.from_numpy(array).to(device=device, dtype=dtype)


@dataclass
class FpgaQwenLayerSummary:
    stack_calls: int = 0
    layer_requests: int = 0
    hidden_upload_bytes: int = 0
    hidden_download_bytes: int = 0
    total_wire_bytes: int = 0
    last_stage_mask: int = 0
    last_active_slot: int = 0


class FpgaQwenLayerBackend:
    def __init__(
        self,
        host: str,
        port: int = 50052,
        timeout: float = 600.0,
        hidden_size: int = HIDDEN_SIZE,
        max_rows: int = MAX_ROWS,
        max_cache_len: int = MAX_CACHE_LEN,
        use_sd_weight: bool = True,
        use_board_rope: bool = True,
    ) -> None:
        if hidden_size != HIDDEN_SIZE:
            raise ValueError(f"qwen_layer hidden_size must be {HIDDEN_SIZE}, got {hidden_size}")
        if max_rows < 1 or max_rows > MAX_ROWS:
            raise ValueError(f"qwen_layer max_rows must be in 1..{MAX_ROWS}")
        if max_cache_len < 1 or max_cache_len > MAX_CACHE_LEN:
            raise ValueError(f"qwen_layer max_cache_len must be in 1..{MAX_CACHE_LEN}")
        if not use_sd_weight:
            raise ValueError("qwen_layer currently requires --fpga-use-sd-weights")
        self.client = FpgaRuntimeClient(host, port, timeout)
        self.hidden_size = hidden_size
        self.max_rows = max_rows
        self.max_cache_len = max_cache_len
        self.use_sd_weight = use_sd_weight
        self.use_board_rope = use_board_rope
        self.summary = FpgaQwenLayerSummary()

    def run_stack(
        self,
        hidden_states: torch.Tensor,
        *,
        num_layers: int,
        cos: torch.Tensor | None,
        sin: torch.Tensor | None,
        eps: float,
        cache_start: int,
        cache_end: int,
    ) -> torch.Tensor:
        if hidden_states.ndim != 3 or hidden_states.shape[0] != 1 or hidden_states.shape[-1] != self.hidden_size:
            raise ValueError(f"qwen_layer expects hidden [1,T,{self.hidden_size}], got {tuple(hidden_states.shape)}")
        row_count = int(hidden_states.shape[1])
        if row_count <= 0 or row_count > self.max_rows:
            raise ValueError(f"qwen_layer row_count must be 1..{self.max_rows}, got {row_count}")
        if cache_end > self.max_cache_len:
            raise ValueError(f"qwen_layer cache_len must be <= {self.max_cache_len}, got {cache_end}")
        if cache_end != cache_start + row_count:
            raise ValueError(f"qwen_layer cache range mismatch: start={cache_start} rows={row_count} end={cache_end}")
        if not self.use_board_rope:
            if cos is None or sin is None:
                raise ValueError("qwen_layer request-payload RoPE mode requires cos/sin tensors")
            if cos.shape != (1, row_count, HEAD_DIM) or sin.shape != cos.shape:
                raise ValueError(f"qwen_layer cos/sin shape mismatch: cos={tuple(cos.shape)} sin={tuple(sin.shape)}")

        hidden_payload = _tensor_to_bf16_le_bytes(hidden_states)
        cos_payload = b"" if self.use_board_rope else _tensor_to_bf16_le_bytes(cos)
        sin_payload = b"" if self.use_board_rope else _tensor_to_bf16_le_bytes(sin)
        output_payload = b""

        for layer_idx in range(num_layers):
            layer_flags = 0
            if layer_idx == 0:
                layer_flags |= QWEN_LAYER_FULL_FLAG_LOAD_HIDDEN
            if layer_idx == num_layers - 1:
                layer_flags |= QWEN_LAYER_FULL_FLAG_RETURN_HIDDEN
            if cache_start == 0:
                layer_flags |= QWEN_LAYER_FULL_FLAG_RESET_KV
            if row_count > 1 and cache_start == 0 and cache_end == row_count:
                layer_flags |= QWEN_LAYER_FULL_FLAG_CAUSAL

            payload = pack_qwen_layer_full_payload(
                layer_id=layer_idx,
                row_count=row_count,
                hidden_size=self.hidden_size,
                num_heads=NUM_HEADS,
                num_kv_heads=NUM_KV_HEADS,
                head_dim=HEAD_DIM,
                cache_start=cache_start,
                cache_len=cache_end,
                eps_bits=_float_to_u32_bits(eps),
                flags=layer_flags,
                hidden_payload=hidden_payload if layer_idx == 0 else b"",
                cos_payload=cos_payload,
                sin_payload=sin_payload,
            )
            response = self.client.request(
                FpgaOpcode.RUN_QWEN_FULL_LAYER,
                payload,
                flags=make_sd_weight_flags(layer_idx),
            )
            if response.status != FpgaStatus.OK:
                message = response.payload.decode("utf-8", errors="replace") if response.payload else response.status.name
                raise RuntimeError(f"FPGA qwen_layer failed at layer {layer_idx}: {message}")
            parsed = unpack_qwen_layer_full_response_payload(response.payload)
            if (
                parsed.layer_id != layer_idx
                or parsed.row_count != row_count
                or parsed.hidden_size != self.hidden_size
                or parsed.cache_len != cache_end
            ):
                raise RuntimeError(
                    "FPGA qwen_layer response metadata mismatch: "
                    f"layer={parsed.layer_id}/{layer_idx} rows={parsed.row_count}/{row_count} "
                    f"hidden={parsed.hidden_size}/{self.hidden_size} cache={parsed.cache_len}/{cache_end}"
                )
            if parsed.stage_mask != QWEN_LAYER_FULL_STAGE_ALL:
                raise RuntimeError(
                    f"FPGA qwen_layer incomplete stage_mask at layer {layer_idx}: 0x{parsed.stage_mask:08x}"
                )
            self.summary.layer_requests += 1
            self.summary.total_wire_bytes += len(payload) + len(response.payload)
            self.summary.last_stage_mask = parsed.stage_mask
            self.summary.last_active_slot = parsed.active_slot
            if layer_idx == 0:
                self.summary.hidden_upload_bytes += len(hidden_payload)
            if layer_idx == num_layers - 1:
                output_payload = parsed.output_payload
                self.summary.hidden_download_bytes += len(output_payload)
            print(
                "[QwenLayer FPGA] "
                f"layer={layer_idx} rows={row_count} cache={cache_end} "
                f"rope={'board' if self.use_board_rope else 'request'} "
                f"stage_mask=0x{parsed.stage_mask:08x} slot={parsed.active_slot} "
                f"avg_hw_ms={(response.hw_time_us or 0) / 1000.0:.3f} "
                f"avg_total_ms={(response.total_time_us or 0) / 1000.0:.3f}"
            )

        self.summary.stack_calls += 1
        return _bf16_bytes_to_tensor(
            output_payload,
            tuple(hidden_states.shape),
            hidden_states.device,
            hidden_states.dtype,
        )

    def summary_dict(self) -> dict[str, object]:
        return {
            **self.summary.__dict__,
            "hidden_size": self.hidden_size,
            "num_heads": NUM_HEADS,
            "num_kv_heads": NUM_KV_HEADS,
            "head_dim": HEAD_DIM,
            "max_rows": self.max_rows,
            "max_cache_len": self.max_cache_len,
            "use_sd_weight": self.use_sd_weight,
            "rope_source": "board_sd_preloaded" if self.use_board_rope else "request_payload",
            "wire_dtype": "bf16_le",
            "board_hidden_flow": "ping_pong_ddr",
            "board_kv_flow": "pl_ddr_kv_cache_direct_qk_read",
            "transport": self.client.summary(),
        }
