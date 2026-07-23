from __future__ import annotations

import numpy as np
import torch

from .fpga_runtime_client import FpgaRuntimeClient
from .protocol import pack_rmsnorm_payload


def float32_to_bf16_uint16(array: np.ndarray) -> np.ndarray:
    values = np.ascontiguousarray(array.astype(np.float32, copy=False))
    bits = values.view(np.uint32)
    lsb = (bits >> 16) & 1
    rounded = bits + np.uint32(0x7FFF) + lsb
    return ((rounded >> 16).astype(np.uint16)).astype("<u2", copy=False)


def bf16_uint16_to_float32(array: np.ndarray) -> np.ndarray:
    words = np.ascontiguousarray(array.astype(np.uint16, copy=False))
    return (words.astype(np.uint32) << 16).view(np.float32)


def float32_to_u32_bits(value: float) -> int:
    return int(np.asarray([value], dtype="<f4").view("<u4")[0])


class FpgaRMSNormBackend:
    def __init__(self, host: str, port: int = 50052, timeout: float = 30.0) -> None:
        self.client = FpgaRuntimeClient(host=host, port=port, timeout=timeout)

    def __call__(self, hidden_states: torch.Tensor, weight: torch.Tensor, eps: float) -> torch.Tensor:
        hidden_shape = tuple(int(dim) for dim in hidden_states.shape)
        hidden_size = hidden_shape[-1]
        element_count = int(np.prod(hidden_shape))
        row_count = element_count // hidden_size

        hidden_np = hidden_states.detach().to(device="cpu", dtype=torch.float32).contiguous().numpy()
        weight_np = weight.detach().to(device="cpu", dtype=torch.float32).contiguous().numpy()
        input_words = float32_to_bf16_uint16(hidden_np).reshape(-1)
        weight_words = float32_to_bf16_uint16(weight_np).reshape(-1)

        payload = pack_rmsnorm_payload(
            row_count=row_count,
            hidden_size=hidden_size,
            eps_bits=float32_to_u32_bits(eps),
            input_payload=input_words.astype("<u2", copy=False).tobytes(),
            weight_payload=weight_words.astype("<u2", copy=False).tobytes(),
        )
        output_payload = self.client.run_rmsnorm_raw(payload)
        output_words = np.frombuffer(output_payload, dtype="<u2")
        output_np = bf16_uint16_to_float32(output_words).reshape(hidden_shape)
        return torch.from_numpy(np.ascontiguousarray(output_np)).to(device=hidden_states.device, dtype=hidden_states.dtype)
