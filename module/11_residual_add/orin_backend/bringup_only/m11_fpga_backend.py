"""Module 11 attention-residual-add backends.

The board-facing backend sends two little-endian BF16 tensors to the AXU9EGB
PS raw TCP server and converts the returned BF16 tensor back to the caller's
device and dtype.
"""

from __future__ import annotations

import socket
import struct
import uuid
from typing import Callable

import numpy as np
import torch


M11_REQUEST_MAGIC = b"OFM11RQ1"
M11_RESPONSE_MAGIC = b"OFM11RP1"
M11_REQUEST_HEADER = struct.Struct("<8sQIIIII")
M11_RESPONSE_HEADER = struct.Struct("<8sQIIII")
M11_HIDDEN_SIZE = 896
M11_MAX_T = 36
CHUNK_SIZE = 1024 * 1024

M11Backend = Callable[[torch.Tensor, torch.Tensor], torch.Tensor]


def float32_to_bf16_uint16(array: np.ndarray) -> np.ndarray:
    values = np.ascontiguousarray(array.astype(np.float32, copy=False))
    bits = values.view(np.uint32)
    lsb = (bits >> 16) & 1
    rounded = bits + np.uint32(0x7FFF) + lsb
    return ((rounded >> 16).astype(np.uint16)).astype("<u2", copy=False)


def bf16_uint16_to_float32(array: np.ndarray) -> np.ndarray:
    words = np.ascontiguousarray(array.astype(np.uint16, copy=False))
    return (words.astype(np.uint32) << 16).view(np.float32)


def _send_all(sock: socket.socket, data: bytes | memoryview) -> None:
    view = memoryview(data)
    while view:
        sent = sock.send(view)
        if sent == 0:
            raise RuntimeError("Module 11 socket connection broken")
        view = view[sent:]


def _recv_exact(sock: socket.socket, byte_count: int) -> bytes:
    chunks: list[bytes] = []
    remaining = byte_count
    while remaining:
        chunk = sock.recv(min(CHUNK_SIZE, remaining))
        if not chunk:
            raise RuntimeError("Module 11 socket closed before response completed")
        chunks.append(chunk)
        remaining -= len(chunk)
    return b"".join(chunks)


def local_bf16_residual_add(
    residual: torch.Tensor, attention: torch.Tensor
) -> torch.Tensor:
    """Mirror BF16 storage, fp32 add and BF16 output rounding."""

    if residual.shape != attention.shape:
        raise ValueError(f"shape mismatch: {residual.shape} vs {attention.shape}")
    shape = tuple(int(dim) for dim in residual.shape)
    residual_np = residual.detach().to("cpu", torch.float32).numpy()
    attention_np = attention.detach().to("cpu", torch.float32).numpy()
    residual_f32 = bf16_uint16_to_float32(
        float32_to_bf16_uint16(residual_np)
    ).reshape(shape)
    attention_f32 = bf16_uint16_to_float32(
        float32_to_bf16_uint16(attention_np)
    ).reshape(shape)
    output_f32 = bf16_uint16_to_float32(
        float32_to_bf16_uint16(residual_f32 + attention_f32)
    ).reshape(shape)
    return torch.from_numpy(output_f32.copy()).to(
        device=residual.device, dtype=residual.dtype
    )


class RawEthernetM11Client:
    """Call the AXU9EGB Module 11 lwIP service."""

    def __init__(
        self, host: str, port: int = 50053, timeout: float = 30.0
    ) -> None:
        self.host = host
        self.port = port
        self.timeout = timeout
        self.last_hw_time_us: int | None = None
        self.last_total_time_us: int | None = None

    def __call__(
        self, residual: torch.Tensor, attention: torch.Tensor
    ) -> torch.Tensor:
        if residual.shape != attention.shape:
            raise ValueError(
                f"shape mismatch: {tuple(residual.shape)} vs {tuple(attention.shape)}"
            )
        if residual.ndim < 2 or int(residual.shape[-1]) != M11_HIDDEN_SIZE:
            raise ValueError(
                f"expected [..., T, {M11_HIDDEN_SIZE}], got {tuple(residual.shape)}"
            )

        element_count = residual.numel()
        if element_count % M11_HIDDEN_SIZE:
            raise ValueError(f"invalid element count: {element_count}")
        token_count = element_count // M11_HIDDEN_SIZE
        if token_count < 1 or token_count > M11_MAX_T:
            raise ValueError(f"T={token_count} outside supported range 1..{M11_MAX_T}")

        residual_np = (
            residual.detach()
            .to(device="cpu", dtype=torch.float32)
            .contiguous()
            .numpy()
        )
        attention_np = (
            attention.detach()
            .to(device="cpu", dtype=torch.float32)
            .contiguous()
            .numpy()
        )
        residual_payload = float32_to_bf16_uint16(residual_np).tobytes()
        attention_payload = float32_to_bf16_uint16(attention_np).tobytes()
        request_id = uuid.uuid4().int & 0xFFFFFFFFFFFFFFFF
        header = M11_REQUEST_HEADER.pack(
            M11_REQUEST_MAGIC,
            request_id,
            token_count,
            M11_HIDDEN_SIZE,
            len(residual_payload),
            len(attention_payload),
            0,
        )

        with socket.create_connection(
            (self.host, self.port), timeout=self.timeout
        ) as sock:
            sock.settimeout(self.timeout)
            sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            _send_all(sock, header)
            _send_all(sock, residual_payload)
            _send_all(sock, attention_payload)

            response_raw = _recv_exact(sock, M11_RESPONSE_HEADER.size)
            (
                magic,
                response_id,
                status,
                output_bytes,
                hw_time_us,
                total_time_us,
            ) = M11_RESPONSE_HEADER.unpack(response_raw)
            if magic != M11_RESPONSE_MAGIC:
                raise RuntimeError(f"bad Module 11 response magic: {magic!r}")
            if response_id != request_id:
                raise RuntimeError(
                    f"Module 11 request ID mismatch: {response_id} != {request_id}"
                )
            payload = _recv_exact(sock, int(output_bytes))

        self.last_hw_time_us = int(hw_time_us)
        self.last_total_time_us = int(total_time_us)
        if status != 0:
            message = payload.decode("utf-8", errors="replace")
            raise RuntimeError(f"Module 11 server error: {message or status}")

        expected_bytes = element_count * np.dtype("<u2").itemsize
        if output_bytes != expected_bytes:
            raise RuntimeError(
                f"Module 11 output byte count {output_bytes} != {expected_bytes}"
            )
        output_words = np.frombuffer(payload, dtype="<u2")
        output_np = bf16_uint16_to_float32(output_words).reshape(
            tuple(int(dim) for dim in residual.shape))
        return torch.from_numpy(output_np.copy()).to(
            device=residual.device, dtype=residual.dtype
        )


def make_m11_backend(
    name: str,
    host: str | None = None,
    port: int = 50053,
    timeout: float = 30.0,
) -> M11Backend | None:
    if name == "torch":
        return None
    if name in ("local-bf16", "local-fp32"):
        return local_bf16_residual_add
    if name == "raw-ethernet":
        if not host:
            raise ValueError("--m11-host is required for raw-ethernet")
        return RawEthernetM11Client(host=host, port=port, timeout=timeout)
    raise ValueError(f"unknown Module 11 backend: {name}")
