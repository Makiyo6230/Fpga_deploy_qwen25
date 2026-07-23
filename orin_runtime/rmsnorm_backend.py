from __future__ import annotations

import numpy as np
import socket
import struct
import uuid
import torch

try:
    from .fpga_runtime_client import FpgaRuntimeClient
    from .protocol import pack_rmsnorm_payload
except ImportError:
    from fpga_runtime_client import FpgaRuntimeClient
    from protocol import pack_rmsnorm_payload

RAW_REQUEST_MAGIC = b"OFRMSRQ1"
RAW_RESPONSE_MAGIC = b"OFRMSRP1"
RAW_REQUEST_HEADER = struct.Struct("<8sQIIIIII")
RAW_RESPONSE_HEADER = struct.Struct("<8sQIIII")
CHUNK_SIZE = 1024 * 1024
DEFAULT_HIDDEN_SIZE = 896
DEFAULT_MAX_ROWS = 36
SUPPORTED_PROTOCOLS = {"generic", "raw-rmsnorm"}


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


def _send_all(sock: socket.socket, data: bytes | memoryview) -> None:
    view = memoryview(data)
    while view:
        sent = sock.send(view)
        if sent == 0:
            raise RuntimeError("socket connection broken")
        view = view[sent:]


def _recv_exact(sock: socket.socket, byte_count: int) -> bytes:
    chunks: list[bytes] = []
    remaining = byte_count
    while remaining:
        chunk = sock.recv(min(CHUNK_SIZE, remaining))
        if not chunk:
            raise RuntimeError("socket connection closed")
        chunks.append(chunk)
        remaining -= len(chunk)
    return b"".join(chunks)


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


class RawRMSNormRuntimeClient:
    """Client for the AXU9EGB board-verified RMSNorm lwIP server.

    The current Vitis app is a single-op raw TCP server, not the future generic
    `OFQWNRQ1` runtime. This adapter keeps the public Orin CLI stable while the
    PS runtime is migrated module by module.
    """

    def __init__(
        self,
        host: str,
        port: int = 50052,
        timeout: float = 30.0,
        hidden_size: int = DEFAULT_HIDDEN_SIZE,
        max_rows: int = DEFAULT_MAX_ROWS,
    ) -> None:
        self.host = host
        self.port = port
        self.timeout = timeout
        self.hidden_size = hidden_size
        self.max_rows = max_rows
        self.last_hw_time_us: int | None = None
        self.last_total_time_us: int | None = None

    def request(
        self,
        row_count: int,
        hidden_size: int,
        eps_bits: int,
        input_payload: bytes,
        weight_payload: bytes,
        flags: int = 0,
    ) -> bytes:
        if row_count < 1 or row_count > self.max_rows:
            raise ValueError(f"row_count {row_count} is outside 1..{self.max_rows}")
        if hidden_size != self.hidden_size:
            raise ValueError(f"hidden_size {hidden_size} does not match expected {self.hidden_size}")

        request_id = uuid.uuid4().int & 0xFFFFFFFFFFFFFFFF
        request_header = RAW_REQUEST_HEADER.pack(
            RAW_REQUEST_MAGIC,
            request_id,
            row_count,
            hidden_size,
            eps_bits,
            len(input_payload),
            len(weight_payload),
            flags,
        )

        with socket.create_connection((self.host, self.port), timeout=self.timeout) as sock:
            sock.settimeout(self.timeout)
            sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            _send_all(sock, request_header)
            _send_all(sock, input_payload)
            _send_all(sock, weight_payload)
            response_header = _recv_exact(sock, RAW_RESPONSE_HEADER.size)
            magic, response_id, status, payload_bytes, hw_time_us, total_time_us = RAW_RESPONSE_HEADER.unpack(
                response_header
            )
            if magic != RAW_RESPONSE_MAGIC:
                raise RuntimeError(f"bad raw RMSNorm response magic: {magic!r}")
            if response_id != request_id:
                raise RuntimeError(f"raw RMSNorm request id mismatch: {response_id} != {request_id}")
            response_payload = _recv_exact(sock, int(payload_bytes))

        self.last_hw_time_us = int(hw_time_us)
        self.last_total_time_us = int(total_time_us)

        if status != 0:
            message = response_payload.decode("utf-8", errors="replace") if response_payload else f"status {status}"
            raise RuntimeError(f"raw RMSNorm server error: {message}")
        return response_payload

    def ping(self) -> None:
        input_payload = np.zeros(self.hidden_size, dtype="<u2").tobytes()
        weight_payload = np.zeros(self.hidden_size, dtype="<u2").tobytes()
        output_payload = self.request(
            row_count=1,
            hidden_size=self.hidden_size,
            eps_bits=float32_to_u32_bits(1.0e-6),
            input_payload=input_payload,
            weight_payload=weight_payload,
        )
        expected_bytes = self.hidden_size * np.dtype("<u2").itemsize
        if len(output_payload) != expected_bytes:
            raise RuntimeError(f"raw RMSNorm ping byte count mismatch: {len(output_payload)} != {expected_bytes}")

    def run_rmsnorm(
        self,
        row_count: int,
        hidden_size: int,
        eps_bits: int,
        input_payload: bytes,
        weight_payload: bytes,
    ) -> bytes:
        return self.request(row_count, hidden_size, eps_bits, input_payload, weight_payload)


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
        if protocol == "generic":
            self.client = GenericRMSNormRuntimeClient(host=host, port=port, timeout=timeout)
        else:
            self.client = RawRMSNormRuntimeClient(
                host=host,
                port=port,
                timeout=timeout,
                hidden_size=hidden_size,
                max_rows=max_rows,
            )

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
            raise RuntimeError(f"raw RMSNorm output element count mismatch: {output_words.size} != {element_count}")
        output_np = bf16_uint16_to_float32(output_words).reshape(hidden_shape)
        return torch.from_numpy(np.ascontiguousarray(output_np)).to(device=hidden_states.device, dtype=hidden_states.dtype)
