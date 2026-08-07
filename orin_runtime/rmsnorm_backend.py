from __future__ import annotations

import numpy as np
import torch

try:
    from .fpga_runtime_client import FpgaRuntimeClient
    from .protocol import pack_rmsnorm_payload
except ImportError:
    from fpga_runtime_client import FpgaRuntimeClient
    from protocol import pack_rmsnorm_payload

DEFAULT_HIDDEN_SIZE = 896
DEFAULT_MAX_ROWS = 36
SUPPORTED_PROTOCOLS = {"generic"}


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


class GenericRMSNormRuntimeClient:
    """Client for the framework-level OFQWNRQ1 runtime protocol."""

    def __init__(self, host: str, port: int = 50052, timeout: float = 30.0) -> None:
        self.client = FpgaRuntimeClient(host=host, port=port, timeout=timeout)

    @property
    def last_hw_time_us(self) -> int | None:
        return self.client.last_hw_time_us

    @property
    def last_total_time_us(self) -> int | None:
        return self.client.last_total_time_us

    def ping(self) -> None:
        self.client.ping()

    def run_rmsnorm(
        self,
        row_count: int,
        hidden_size: int,
        eps_bits: int,
        input_payload: bytes,
        weight_payload: bytes,
    ) -> bytes:
        payload = pack_rmsnorm_payload(
            row_count=row_count,
            hidden_size=hidden_size,
            eps_bits=eps_bits,
            input_payload=input_payload,
            weight_payload=weight_payload,
        )
        return self.client.run_rmsnorm_raw(payload)

    def summary(self) -> dict[str, object]:
        return self.client.summary()


class FpgaRMSNormBackend:
    def __init__(
        self,
        host: str,
        port: int = 50052,
        timeout: float = 30.0,
        protocol: str = "generic",
        hidden_size: int = DEFAULT_HIDDEN_SIZE,
        max_rows: int = DEFAULT_MAX_ROWS,
    ) -> None:
        if protocol not in SUPPORTED_PROTOCOLS:
            supported = ", ".join(sorted(SUPPORTED_PROTOCOLS))
            raise ValueError(f"unsupported RMSNorm FPGA protocol: {protocol}; supported: {supported}")

        self.protocol = protocol
        self.hidden_size = hidden_size
        self.max_rows = max_rows
        self.client = GenericRMSNormRuntimeClient(host=host, port=port, timeout=timeout)

    def __call__(self, hidden_states: torch.Tensor, weight: torch.Tensor, eps: float) -> torch.Tensor:
        hidden_shape = tuple(int(dim) for dim in hidden_states.shape)
        if not hidden_shape:
            raise ValueError("hidden_states must have at least one dimension")

        hidden_size = hidden_shape[-1]
        element_count = int(np.prod(hidden_shape))
        if hidden_size <= 0 or element_count % hidden_size != 0:
            raise ValueError(f"invalid RMSNorm shape: {hidden_shape}")

        weight_count = int(np.prod(tuple(int(dim) for dim in weight.shape)))
        if weight_count != hidden_size:
            raise ValueError(f"weight element count {weight_count} does not match hidden_size {hidden_size}")

        row_count = element_count // hidden_size
        if hidden_size != self.hidden_size:
            raise ValueError(f"hidden_size {hidden_size} does not match expected {self.hidden_size}")
        if row_count < 1 or row_count > self.max_rows:
            raise ValueError(f"row_count {row_count} is outside 1..{self.max_rows}")

        hidden_np = hidden_states.detach().to(device="cpu", dtype=torch.float32).contiguous().numpy()
        weight_np = weight.detach().to(device="cpu", dtype=torch.float32).contiguous().numpy()
        input_words = float32_to_bf16_uint16(hidden_np).reshape(-1)
        weight_words = float32_to_bf16_uint16(weight_np).reshape(-1)

        output_payload = self.client.run_rmsnorm(
            row_count=row_count,
            hidden_size=hidden_size,
            eps_bits=float32_to_u32_bits(eps),
            input_payload=input_words.astype("<u2", copy=False).tobytes(),
            weight_payload=weight_words.astype("<u2", copy=False).tobytes(),
        )
        output_words = np.frombuffer(output_payload, dtype="<u2")
        if output_words.size != element_count:
            raise RuntimeError(f"RMSNorm output element count mismatch: {output_words.size} != {element_count}")
        output_np = bf16_uint16_to_float32(output_words).reshape(hidden_shape)
        return torch.from_numpy(np.ascontiguousarray(output_np)).to(device=hidden_states.device, dtype=hidden_states.dtype)

    def summary(self) -> dict[str, object]:
        return {
            "protocol": self.protocol,
            "hidden_size": self.hidden_size,
            "max_rows": self.max_rows,
            "wire_dtype": "bf16_le",
            "transport": self.client.summary(),
        }
