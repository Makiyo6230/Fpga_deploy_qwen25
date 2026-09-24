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
        pack_add_payload,
        pack_attention_out_proj_payload,
        pack_qkv_projection_payload,
        unpack_qkv_projection_response_payload,
    )
except ImportError:
    from fpga_runtime_client import FpgaRuntimeClient
    from protocol import (
        FpgaOpcode,
        FpgaStatus,
        make_sd_weight_flags,
        pack_add_payload,
        pack_attention_out_proj_payload,
        pack_qkv_projection_payload,
        unpack_qkv_projection_response_payload,
    )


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
class FpgaProjectionSummary:
    qkv_count: int = 0
    attention_out_count: int = 0
    residual_add_count: int = 0
    total_wire_bytes: int = 0


class FpgaQkvProjectionBackend:
    def __init__(
        self,
        host: str,
        port: int,
        timeout: float,
        hidden_size: int = 896,
        num_heads: int = 14,
        num_kv_heads: int = 2,
        head_dim: int = 64,
        max_rows: int = 36,
        use_sd_weight: bool = False,
    ) -> None:
        self.client = FpgaRuntimeClient(host, port, timeout)
        self.hidden_size = hidden_size
        self.num_heads = num_heads
        self.num_kv_heads = num_kv_heads
        self.head_dim = head_dim
        self.max_rows = max_rows
        self.use_sd_weight = use_sd_weight
        self.summary = FpgaProjectionSummary()

    def __call__(
        self,
        hidden_states: torch.Tensor,
        q_weight: torch.Tensor,
        k_weight: torch.Tensor,
        v_weight: torch.Tensor,
        q_bias: torch.Tensor | None,
        k_bias: torch.Tensor | None,
        v_bias: torch.Tensor | None,
        shape: object,
        layer_index: int | None = None,
    ) -> tuple[torch.Tensor, torch.Tensor, torch.Tensor]:
        if hidden_states.ndim != 3 or hidden_states.shape[0] != 1 or hidden_states.shape[-1] != self.hidden_size:
            raise ValueError(f"QKV FPGA path expects [1,T,{self.hidden_size}], got {tuple(hidden_states.shape)}")
        row_count = int(hidden_states.shape[1])
        if row_count <= 0 or row_count > self.max_rows:
            raise ValueError(f"QKV FPGA row_count must be 1..{self.max_rows}, got {row_count}")

        zero_q = torch.zeros(self.hidden_size, device=hidden_states.device, dtype=hidden_states.dtype)
        zero_kv = torch.zeros(self.num_kv_heads * self.head_dim, device=hidden_states.device, dtype=hidden_states.dtype)
        q_bias = zero_q if q_bias is None else q_bias
        k_bias = zero_kv if k_bias is None else k_bias
        v_bias = zero_kv if v_bias is None else v_bias

        x_payload = _tensor_to_bf16_le_bytes(hidden_states)
        flags = 0
        if self.use_sd_weight and layer_index is not None:
            flags = make_sd_weight_flags(layer_index)
            wq_payload = b""
            wk_payload = b""
            wv_payload = b""
            bq_payload = b""
            bk_payload = b""
            bv_payload = b""
        else:
            wq_payload = _tensor_to_bf16_le_bytes(q_weight)
            wk_payload = _tensor_to_bf16_le_bytes(k_weight)
            wv_payload = _tensor_to_bf16_le_bytes(v_weight)
            bq_payload = _tensor_to_bf16_le_bytes(q_bias)
            bk_payload = _tensor_to_bf16_le_bytes(k_bias)
            bv_payload = _tensor_to_bf16_le_bytes(v_bias)
        payload = pack_qkv_projection_payload(
            row_count,
            self.hidden_size,
            self.num_heads,
            self.num_kv_heads,
            self.head_dim,
            x_payload,
            wq_payload,
            wk_payload,
            wv_payload,
            bq_payload,
            bk_payload,
            bv_payload,
        )
        raw_response = self.client.request(FpgaOpcode.RUN_QKV_PROJECTION, payload, flags=flags)
        if raw_response.status != FpgaStatus.OK:
            message = raw_response.payload.decode("utf-8", errors="replace") if raw_response.payload else raw_response.status.name
            raise RuntimeError(f"FPGA QKV projection failed: {message}")
        response = unpack_qkv_projection_response_payload(raw_response.payload)
        query_2d = _bf16_bytes_to_tensor(response.q_payload, (1, row_count, self.hidden_size), hidden_states.device, hidden_states.dtype)
        key_2d = _bf16_bytes_to_tensor(
            response.k_payload,
            (1, row_count, self.num_kv_heads * self.head_dim),
            hidden_states.device,
            hidden_states.dtype,
        )
        value_2d = _bf16_bytes_to_tensor(
            response.v_payload,
            (1, row_count, self.num_kv_heads * self.head_dim),
            hidden_states.device,
            hidden_states.dtype,
        )
        query = query_2d.view(1, row_count, self.num_heads, self.head_dim).transpose(1, 2)
        key = key_2d.view(1, row_count, self.num_kv_heads, self.head_dim).transpose(1, 2)
        value = value_2d.view(1, row_count, self.num_kv_heads, self.head_dim).transpose(1, 2)
        self.summary.qkv_count += 1
        self._accumulate(payload, response.q_payload + response.k_payload + response.v_payload)
        return query, key, value

    def _accumulate(self, payload: bytes, response_payload: bytes) -> None:
        self.summary.total_wire_bytes += len(payload) + len(response_payload)

    def summary_dict(self) -> dict[str, object]:
        return {
            **self.summary.__dict__,
            "hidden_size": self.hidden_size,
            "num_heads": self.num_heads,
            "num_kv_heads": self.num_kv_heads,
            "head_dim": self.head_dim,
            "max_rows": self.max_rows,
            "use_sd_weight": self.use_sd_weight,
            "wire_dtype": "bf16_le",
            "transport": self.client.summary(),
        }


class FpgaAttentionOutProjBackend:
    def __init__(
        self,
        host: str,
        port: int,
        timeout: float,
        hidden_size: int = 896,
        max_rows: int = 36,
        use_sd_weight: bool = False,
    ) -> None:
        self.client = FpgaRuntimeClient(host, port, timeout)
        self.hidden_size = hidden_size
        self.max_rows = max_rows
        self.use_sd_weight = use_sd_weight
        self.summary = FpgaProjectionSummary()

    def __call__(
        self,
        context: torch.Tensor,
        weight: torch.Tensor,
        bias: torch.Tensor | None,
        layer_index: int | None = None,
    ) -> torch.Tensor:
        if context.ndim != 4 or context.shape[0] != 1:
            raise ValueError(f"Attention out FPGA path expects [1,H,T,D], got {tuple(context.shape)}")
        batch_size, num_heads, row_count, head_dim = context.shape
        x = context.transpose(1, 2).contiguous().reshape(batch_size, row_count, num_heads * head_dim)
        if x.shape[-1] != self.hidden_size or row_count <= 0 or row_count > self.max_rows:
            raise ValueError(f"Attention out FPGA shape mismatch: {tuple(x.shape)}")
        x_payload = _tensor_to_bf16_le_bytes(x)
        flags = 0
        if self.use_sd_weight and layer_index is not None:
            flags = make_sd_weight_flags(layer_index)
            weight_payload = b""
        else:
            weight_payload = _tensor_to_bf16_le_bytes(weight)
        payload = pack_attention_out_proj_payload(row_count, self.hidden_size, x_payload, weight_payload)
        raw_response = self.client.request(FpgaOpcode.RUN_ATTENTION_OUT_PROJ, payload, flags=flags)
        if raw_response.status != FpgaStatus.OK:
            message = raw_response.payload.decode("utf-8", errors="replace") if raw_response.payload else raw_response.status.name
            raise RuntimeError(f"FPGA attention output projection failed: {message}")
        response = raw_response.payload
        output = _bf16_bytes_to_tensor(response, tuple(x.shape), context.device, context.dtype)
        if bias is not None:
            output = output + bias.to(device=output.device, dtype=output.dtype)
        self.summary.attention_out_count += 1
        self._accumulate(payload, response)
        print(
            "[AttentionOut FPGA] "
            f"call={self.summary.attention_out_count} rows={row_count} "
            f"total_ms={(self.client.last_total_time_us or 0) / 1000.0:.3f}"
        )
        return output

    def _accumulate(self, payload: bytes, response_payload: bytes) -> None:
        self.summary.total_wire_bytes += len(payload) + len(response_payload)

    def summary_dict(self) -> dict[str, object]:
        return {
            **self.summary.__dict__,
            "hidden_size": self.hidden_size,
            "max_rows": self.max_rows,
            "use_sd_weight": self.use_sd_weight,
            "wire_dtype": "bf16_le",
            "transport": self.client.summary(),
        }


class FpgaResidualAddBackend:
    def __init__(self, host: str, port: int, timeout: float, hidden_size: int = 896, max_rows: int = 36) -> None:
        self.client = FpgaRuntimeClient(host, port, timeout)
        self.hidden_size = hidden_size
        self.max_rows = max_rows
        self.summary = FpgaProjectionSummary()

    def __call__(self, residual: torch.Tensor, update: torch.Tensor) -> torch.Tensor:
        if residual.shape != update.shape or residual.ndim != 3 or residual.shape[0] != 1:
            raise ValueError(f"Residual add FPGA shape mismatch: {tuple(residual.shape)} vs {tuple(update.shape)}")
        row_count = int(residual.shape[1])
        if residual.shape[-1] != self.hidden_size or row_count <= 0 or row_count > self.max_rows:
            raise ValueError(f"Residual add FPGA expects [1,T,{self.hidden_size}], got {tuple(residual.shape)}")
        residual_payload = _tensor_to_bf16_le_bytes(residual)
        update_payload = _tensor_to_bf16_le_bytes(update)
        payload = pack_add_payload(row_count, self.hidden_size, residual_payload, update_payload)
        response = self.client.run_add_raw(payload)
        output = _bf16_bytes_to_tensor(response, tuple(residual.shape), residual.device, residual.dtype)
        self.summary.residual_add_count += 1
        self._accumulate(payload, response)
        return output

    def _accumulate(self, payload: bytes, response_payload: bytes) -> None:
        self.summary.total_wire_bytes += len(payload) + len(response_payload)

    def summary_dict(self) -> dict[str, object]:
        return {
            **self.summary.__dict__,
            "hidden_size": self.hidden_size,
            "max_rows": self.max_rows,
            "wire_dtype": "bf16_le",
            "transport": self.client.summary(),
        }
