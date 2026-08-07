from __future__ import annotations

from dataclasses import dataclass

import numpy as np
import torch

try:
    from .fpga_runtime_client import FpgaRuntimeClient
    from .protocol import (
        pack_qk_softmax_payload,
        pack_rope_payload,
        unpack_qk_softmax_response_payload,
        unpack_rope_response_payload,
    )
    from .rmsnorm_backend import bf16_uint16_to_float32, float32_to_bf16_uint16
except ImportError:
    from fpga_runtime_client import FpgaRuntimeClient
    from protocol import (
        pack_qk_softmax_payload,
        pack_rope_payload,
        unpack_qk_softmax_response_payload,
        unpack_rope_response_payload,
    )
    from rmsnorm_backend import bf16_uint16_to_float32, float32_to_bf16_uint16


def _tensor_to_bf16_bytes(tensor: torch.Tensor) -> bytes:
    array = (
        tensor.detach()
        .to(device="cpu", dtype=torch.float32)
        .contiguous()
        .numpy()
    )
    return float32_to_bf16_uint16(array).reshape(-1).astype("<u2", copy=False).tobytes()


def _bf16_bytes_to_tensor(
    payload: bytes,
    shape: tuple[int, ...],
    device: torch.device,
    dtype: torch.dtype,
) -> torch.Tensor:
    words = np.frombuffer(payload, dtype="<u2").copy()
    array = bf16_uint16_to_float32(words).reshape(shape)
    return torch.from_numpy(array).to(device=device, dtype=dtype)


@dataclass
class RopeQkSummary:
    fpga_calls: int = 0
    fallback_calls: int = 0
    tokens: int = 0
    total_wire_bytes: int = 0


class FpgaRopeBackend:
    def __init__(
        self,
        host: str,
        port: int = 50052,
        timeout: float = 30.0,
        num_heads: int = 14,
        num_kv_heads: int = 2,
        head_dim: int = 64,
    ) -> None:
        self.client = FpgaRuntimeClient(host, port, timeout)
        self.num_heads = num_heads
        self.num_kv_heads = num_kv_heads
        self.head_dim = head_dim
        self.summary_state = RopeQkSummary()

    def __call__(
        self,
        query: torch.Tensor,
        key: torch.Tensor,
        cos: torch.Tensor,
        sin: torch.Tensor,
    ) -> tuple[torch.Tensor, torch.Tensor]:
        if query.ndim != 4 or key.ndim != 4 or cos.ndim != 3 or sin.ndim != 3:
            raise ValueError("RoPE FPGA path expects query/key rank 4 and cos/sin rank 3")
        if query.shape[0] != 1 or key.shape[0] != 1:
            raise ValueError(f"RoPE FPGA path expects batch=1, got query={tuple(query.shape)} key={tuple(key.shape)}")
        if query.shape[1] != self.num_heads or key.shape[1] != self.num_kv_heads:
            raise ValueError(f"RoPE FPGA head mismatch: query={tuple(query.shape)} key={tuple(key.shape)}")
        if query.shape[-1] != self.head_dim or key.shape[-1] != self.head_dim:
            raise ValueError(f"RoPE FPGA head_dim mismatch: query={tuple(query.shape)} key={tuple(key.shape)}")
        if cos.shape != (1, query.shape[2], self.head_dim) or sin.shape != cos.shape:
            raise ValueError(f"RoPE FPGA cos/sin shape mismatch: cos={tuple(cos.shape)} sin={tuple(sin.shape)}")

        seq_len = int(query.shape[2])
        q_tiles: list[torch.Tensor] = []
        k_tiles: list[torch.Tensor] = []
        for token_idx in range(seq_len):
            q_flat = query[:, :, token_idx : token_idx + 1, :].transpose(1, 2).contiguous()
            k_flat = key[:, :, token_idx : token_idx + 1, :].transpose(1, 2).contiguous()
            q_payload = _tensor_to_bf16_bytes(q_flat.reshape(1, 1, self.num_heads * self.head_dim))
            k_payload = _tensor_to_bf16_bytes(k_flat.reshape(1, 1, self.num_kv_heads * self.head_dim))
            cos_payload = _tensor_to_bf16_bytes(cos[:, token_idx : token_idx + 1, :])
            sin_payload = _tensor_to_bf16_bytes(sin[:, token_idx : token_idx + 1, :])
            payload = pack_rope_payload(
                1,
                self.num_heads,
                self.num_kv_heads,
                self.head_dim,
                q_payload,
                k_payload,
                cos_payload,
                sin_payload,
            )
            response = unpack_rope_response_payload(self.client.run_rope_raw(payload))
            q_tiles.append(
                _bf16_bytes_to_tensor(
                    response.q_payload,
                    (1, self.num_heads, 1, self.head_dim),
                    query.device,
                    query.dtype,
                )
            )
            k_tiles.append(
                _bf16_bytes_to_tensor(
                    response.k_payload,
                    (1, self.num_kv_heads, 1, self.head_dim),
                    key.device,
                    key.dtype,
                )
            )
            self.summary_state.fpga_calls += 1
            self.summary_state.tokens += 1
            self.summary_state.total_wire_bytes += len(payload) + len(response.q_payload) + len(response.k_payload)

        return torch.cat(q_tiles, dim=2), torch.cat(k_tiles, dim=2)

    def summary(self) -> dict[str, object]:
        return {
            "fpga_calls": self.summary_state.fpga_calls,
            "fallback_calls": self.summary_state.fallback_calls,
            "tokens": self.summary_state.tokens,
            "wire_dtype": "bf16_le",
            "total_wire_bytes": self.summary_state.total_wire_bytes,
            "transport": self.client.summary(),
        }


class FpgaQKSoftmaxBackend:
    def __init__(
        self,
        host: str,
        port: int = 50052,
        timeout: float = 30.0,
        num_heads: int = 14,
        num_kv_heads: int = 2,
        head_dim: int = 64,
        fixed_cache_len: int = 64,
    ) -> None:
        self.client = FpgaRuntimeClient(host, port, timeout)
        self.num_heads = num_heads
        self.num_kv_heads = num_kv_heads
        self.head_dim = head_dim
        self.fixed_cache_len = fixed_cache_len
        self.summary_state = RopeQkSummary()
        self.last_weights: torch.Tensor | None = None

    def __call__(
        self,
        query: torch.Tensor,
        key_cache: torch.Tensor,
        value_cache: torch.Tensor,
    ) -> torch.Tensor | None:
        if query.ndim != 4 or key_cache.ndim != 4 or value_cache.ndim != 4:
            self.summary_state.fallback_calls += 1
            return None
        batch, heads, query_len, head_dim = query.shape
        kv_batch, kv_heads, key_len, kv_dim = key_cache.shape
        expected_kv = (batch, self.num_kv_heads, key_len, self.head_dim)
        if (
            batch != 1
            or heads != self.num_heads
            or head_dim != self.head_dim
            or tuple(key_cache.shape) != expected_kv
            or tuple(value_cache.shape) != expected_kv
            or kv_batch != 1
            or kv_heads != self.num_kv_heads
            or kv_dim != self.head_dim
            or query_len < 1
            or query_len > 36
            or key_len < 1
            or key_len > self.fixed_cache_len
        ):
            self.summary_state.fallback_calls += 1
            return None

        causal = 1 if query_len > 1 and query_len == key_len else 0
        q_payload = _tensor_to_bf16_bytes(query)
        k_payload = _tensor_to_bf16_bytes(key_cache)
        v_payload = _tensor_to_bf16_bytes(value_cache)
        payload = pack_qk_softmax_payload(
            query_len,
            key_len,
            self.num_heads,
            self.num_kv_heads,
            self.head_dim,
            q_payload,
            k_payload,
            v_payload,
            flags=causal,
        )
        response = unpack_qk_softmax_response_payload(self.client.run_qk_softmax_raw(payload))
        context_btad = _bf16_bytes_to_tensor(
            response.context_payload,
            (1, query_len, self.num_heads, self.head_dim),
            query.device,
            query.dtype,
        )
        context = context_btad.transpose(1, 2).contiguous()
        self.last_weights = _bf16_bytes_to_tensor(
            response.weights_payload,
            (1, self.num_heads, query_len, key_len),
            query.device,
            query.dtype,
        )
        self.summary_state.fpga_calls += 1
        self.summary_state.tokens += 1
        self.summary_state.total_wire_bytes += len(payload) + len(response.context_payload) + len(response.weights_payload)
        return context

    def summary(self) -> dict[str, object]:
        return {
            "fpga_calls": self.summary_state.fpga_calls,
            "fallback_calls": self.summary_state.fallback_calls,
            "tokens": self.summary_state.tokens,
            "fixed_cache_len": self.fixed_cache_len,
            "wire_dtype": "bf16_le",
            "total_wire_bytes": self.summary_state.total_wire_bytes,
            "transport": self.client.summary(),
        }
