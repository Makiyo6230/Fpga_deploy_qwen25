from __future__ import annotations

import socket
import struct
import uuid

import numpy as np
import torch

try:
    from .fpga_runtime_client import FpgaRuntimeClient
    from .protocol import (
        KV_GQA_FLAG_DEBUG_REPEAT,
        KV_GQA_FLAG_RESET_SESSION,
        pack_kv_gqa_payload,
        unpack_kv_gqa_response_payload,
    )
    from .rmsnorm_backend import bf16_uint16_to_float32, float32_to_bf16_uint16
except ImportError:
    from fpga_runtime_client import FpgaRuntimeClient
    from protocol import (
        KV_GQA_FLAG_DEBUG_REPEAT,
        KV_GQA_FLAG_RESET_SESSION,
        pack_kv_gqa_payload,
        unpack_kv_gqa_response_payload,
    )
    from rmsnorm_backend import bf16_uint16_to_float32, float32_to_bf16_uint16


RAW_KV_REQUEST_MAGIC = b"OFKVRQ01"
RAW_KV_RESPONSE_MAGIC = b"OFKVRP01"
RAW_KV_REQUEST_HEADER = struct.Struct("<8sQIIIIII")
RAW_KV_RESPONSE_HEADER = struct.Struct("<8sQIIII")
CHUNK_SIZE = 1024 * 1024
DEFAULT_GENERIC_PORT = 50052
DEFAULT_RAW_PORT = 50053
DEFAULT_MAX_UPDATE_TOKENS = 64
SUPPORTED_PROTOCOLS = {"generic", "raw-kv-gqa"}


def _tensor_to_float32_numpy(tensor: torch.Tensor) -> np.ndarray:
    return tensor.detach().to(device="cpu", dtype=torch.float32).contiguous().numpy()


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


def _encode_kv_tensors(key: torch.Tensor, value: torch.Tensor) -> tuple[np.ndarray, np.ndarray, int]:
    key_np = _tensor_to_float32_numpy(key)
    value_np = _tensor_to_float32_numpy(value)
    if key_np.ndim != 4 or key_np.shape[0] != 1 or key_np.shape[1] != 2 or key_np.shape[3] != 64:
        raise ValueError(f"key must have shape [1, 2, T, 64], got {key_np.shape}")
    if value_np.shape != key_np.shape:
        raise ValueError(f"value shape {value_np.shape} does not match key shape {key_np.shape}")

    token_count = int(key_np.shape[2])
    key_words = float32_to_bf16_uint16(key_np).reshape(-1).astype("<u2", copy=False)
    value_words = float32_to_bf16_uint16(value_np).reshape(-1).astype("<u2", copy=False)
    return key_words, value_words, token_count


def _decode_debug_repeat(
    debug_payload: bytes,
    cache_len: int,
) -> tuple[torch.Tensor, torch.Tensor]:
    words_per_tensor = 14 * cache_len * 64
    words = np.frombuffer(debug_payload, dtype="<u2")
    if words.size != 2 * words_per_tensor:
        raise RuntimeError("KV/GQA debug payload length mismatch")
    repeated_key = torch.from_numpy(
        bf16_uint16_to_float32(words[:words_per_tensor]).reshape(1, 14, cache_len, 64).copy()
    )
    repeated_value = torch.from_numpy(
        bf16_uint16_to_float32(words[words_per_tensor:]).reshape(1, 14, cache_len, 64).copy()
    )
    return repeated_key, repeated_value


class GenericKvGqaRuntimeClient:
    """Client for KV-cache update plus optional GQA debug repeat over OFQWNRQ1."""

    def __init__(self, host: str, port: int = DEFAULT_GENERIC_PORT, timeout: float = 30.0) -> None:
        self.client = FpgaRuntimeClient(host=host, port=port, timeout=timeout)
        self.last_repeated_key: torch.Tensor | None = None
        self.last_repeated_value: torch.Tensor | None = None

    @property
    def last_hw_time_us(self) -> int | None:
        return self.client.last_hw_time_us

    @property
    def last_total_time_us(self) -> int | None:
        return self.client.last_total_time_us

    def ping(self) -> None:
        self.client.ping()

    def update(
        self,
        key: torch.Tensor,
        value: torch.Tensor,
        layer_id: int,
        start_pos: int,
        reset_session: bool = False,
        debug_repeat: bool = False,
    ) -> int:
        key_words, value_words, token_count = _encode_kv_tensors(key, value)
        flags = (KV_GQA_FLAG_RESET_SESSION if reset_session else 0) | (
            KV_GQA_FLAG_DEBUG_REPEAT if debug_repeat else 0
        )
        payload = pack_kv_gqa_payload(
            layer_id=int(layer_id),
            start_pos=int(start_pos),
            token_count=token_count,
            flags=flags,
            key_payload=key_words.tobytes(),
            value_payload=value_words.tobytes(),
        )
        response_payload = self.client.run_kv_cache_update_raw(payload)
        cache_len, debug_payload = unpack_kv_gqa_response_payload(response_payload)

        self.last_repeated_key = None
        self.last_repeated_value = None
        if debug_repeat:
            expected_cache_len = int(start_pos + token_count)
            if cache_len != expected_cache_len:
                raise RuntimeError(f"debug cache_len mismatch: {cache_len} != {expected_cache_len}")
            self.last_repeated_key, self.last_repeated_value = _decode_debug_repeat(debug_payload, cache_len)
        elif debug_payload:
            raise RuntimeError("KV/GQA returned debug payload without debug_repeat")
        return cache_len

    def summary(self) -> dict[str, object]:
        return self.client.summary()


class RawKvGqaRuntimeClient:
    """Client for the legacy OFKVRQ01 KV/GQA raw TCP server on port 50053."""

    def __init__(self, host: str, port: int = DEFAULT_RAW_PORT, timeout: float = 30.0) -> None:
        self.host = host
        self.port = port
        self.timeout = timeout
        self.last_hw_time_us: int | None = None
        self.last_total_time_us: int | None = None
        self.last_repeated_key: torch.Tensor | None = None
        self.last_repeated_value: torch.Tensor | None = None

    def ping(self) -> None:
        raise RuntimeError("raw KV/GQA server has no side-effect-free ping; use generic protocol for --fpga-ping")

    def update(
        self,
        key: torch.Tensor,
        value: torch.Tensor,
        layer_id: int,
        start_pos: int,
        reset_session: bool = False,
        debug_repeat: bool = False,
    ) -> int:
        key_words, value_words, token_count = _encode_kv_tensors(key, value)
        flags = (KV_GQA_FLAG_RESET_SESSION if reset_session else 0) | (
            KV_GQA_FLAG_DEBUG_REPEAT if debug_repeat else 0
        )
        request_id = uuid.uuid4().int & 0xFFFFFFFFFFFFFFFF
        header = RAW_KV_REQUEST_HEADER.pack(
            RAW_KV_REQUEST_MAGIC,
            request_id,
            int(layer_id),
            int(start_pos),
            token_count,
            key_words.nbytes,
            value_words.nbytes,
            flags,
        )

        with socket.create_connection((self.host, self.port), timeout=self.timeout) as sock:
            sock.settimeout(self.timeout)
            sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            _send_all(sock, header)
            _send_all(sock, key_words.tobytes())
            _send_all(sock, value_words.tobytes())
            magic, response_id, status, cache_len, hw_time_us, total_time_us = RAW_KV_RESPONSE_HEADER.unpack(
                _recv_exact(sock, RAW_KV_RESPONSE_HEADER.size)
            )
            debug_payload = b""
            if debug_repeat and status == 0:
                debug_bytes = 2 * 14 * int(cache_len) * 64 * 2
                debug_payload = _recv_exact(sock, debug_bytes)

        if magic != RAW_KV_RESPONSE_MAGIC or response_id != request_id:
            raise RuntimeError("KV/GQA response header mismatch")
        self.last_hw_time_us = int(hw_time_us)
        self.last_total_time_us = int(total_time_us)
        if status != 0:
            raise RuntimeError(f"KV/GQA FPGA status={status}")

        self.last_repeated_key = None
        self.last_repeated_value = None
        if debug_repeat:
            expected_cache_len = int(start_pos + token_count)
            if cache_len != expected_cache_len:
                raise RuntimeError(f"debug cache_len mismatch: {cache_len} != {expected_cache_len}")
            self.last_repeated_key, self.last_repeated_value = _decode_debug_repeat(debug_payload, int(cache_len))
        return int(cache_len)

    def summary(self) -> dict[str, object]:
        return {
            "endpoint": f"{self.host}:{self.port}",
            "note": "legacy raw-kv-gqa client records board times only; use generic protocol for full transport metrics",
        }


class FpgaKvGqaClient:
    def __init__(
        self,
        host: str,
        port: int | None = None,
        timeout: float = 30.0,
        protocol: str = "generic",
    ) -> None:
        if protocol not in SUPPORTED_PROTOCOLS:
            supported = ", ".join(sorted(SUPPORTED_PROTOCOLS))
            raise ValueError(f"unsupported KV/GQA FPGA protocol: {protocol}; supported: {supported}")

        self.protocol = protocol
        if protocol == "generic":
            self.client = GenericKvGqaRuntimeClient(
                host=host,
                port=DEFAULT_GENERIC_PORT if port is None else port,
                timeout=timeout,
            )
        else:
            self.client = RawKvGqaRuntimeClient(
                host=host,
                port=DEFAULT_RAW_PORT if port is None else port,
                timeout=timeout,
            )

    @property
    def last_hw_time_us(self) -> int | None:
        return self.client.last_hw_time_us

    @property
    def last_total_time_us(self) -> int | None:
        return self.client.last_total_time_us

    @property
    def last_repeated_key(self) -> torch.Tensor | None:
        return self.client.last_repeated_key

    @property
    def last_repeated_value(self) -> torch.Tensor | None:
        return self.client.last_repeated_value

    def ping(self) -> None:
        self.client.ping()

    def update(
        self,
        key: torch.Tensor,
        value: torch.Tensor,
        layer_id: int,
        start_pos: int,
        reset_session: bool = False,
        debug_repeat: bool = False,
    ) -> int:
        return self.client.update(
            key=key,
            value=value,
            layer_id=layer_id,
            start_pos=start_pos,
            reset_session=reset_session,
            debug_repeat=debug_repeat,
        )

    def summary(self) -> dict[str, object]:
        return self.client.summary()


class FpgaKvGqaMirror:
    """Mirror post-RoPE K/V slices into board cache and expose repeated K/V when requested."""

    def __init__(
        self,
        host: str,
        port: int | None = None,
        timeout: float = 30.0,
        protocol: str = "generic",
        max_update_tokens: int = DEFAULT_MAX_UPDATE_TOKENS,
        debug_repeat: bool = False,
    ) -> None:
        if max_update_tokens < 1:
            raise ValueError("max_update_tokens must be positive")
        self.client = FpgaKvGqaClient(host=host, port=port, timeout=timeout, protocol=protocol)
        self.protocol = protocol
        self.max_update_tokens = max_update_tokens
        self.debug_repeat = debug_repeat
        self.last_debug_repeat = False
        self.update_count = 0
        self.total_wire_bytes = 0

    @property
    def last_repeated_key(self) -> torch.Tensor | None:
        return self.client.last_repeated_key

    @property
    def last_repeated_value(self) -> torch.Tensor | None:
        return self.client.last_repeated_value

    def update(
        self,
        key: torch.Tensor,
        value: torch.Tensor,
        layer_id: int,
        start_pos: int,
        debug_repeat: bool | None = None,
    ) -> int:
        if key.ndim != 4 or key.shape[0] != 1 or key.shape[1] != 2 or key.shape[3] != 64:
            raise ValueError(f"KV mirror expected key [1, 2, T, 64], got {tuple(key.shape)}")
        if value.shape != key.shape:
            raise ValueError(f"KV mirror value shape {tuple(value.shape)} != key shape {tuple(key.shape)}")

        token_count = int(key.shape[2])
        if token_count == 0:
            return start_pos

        cache_len = start_pos
        emit_debug = self.debug_repeat if debug_repeat is None else debug_repeat
        self.last_debug_repeat = emit_debug
        for offset in range(0, token_count, self.max_update_tokens):
            end = min(offset + self.max_update_tokens, token_count)
            chunk_key = key[:, :, offset:end, :]
            chunk_value = value[:, :, offset:end, :]
            chunk_start = start_pos + offset
            if emit_debug and chunk_start + (end - offset) > self.max_update_tokens:
                raise RuntimeError(
                    "KV/GQA FPGA attention path currently requires cache_len "
                    f"<= {self.max_update_tokens}, got {chunk_start + (end - offset)}"
                )
            chunk_debug = emit_debug
            cache_len = self.client.update(
                chunk_key,
                chunk_value,
                layer_id=layer_id,
                start_pos=chunk_start,
                reset_session=(chunk_start == 0),
                debug_repeat=chunk_debug,
            )
            expected_cache_len = start_pos + end
            if cache_len != expected_cache_len:
                raise RuntimeError(
                    f"KV/GQA cache length mismatch at layer {layer_id}: {cache_len} != {expected_cache_len}"
            )
            self.update_count += 1
            self.total_wire_bytes += int(chunk_key.numel() + chunk_value.numel()) * 2
        return cache_len

    def summary(self) -> dict[str, object]:
        return {
            "protocol": self.protocol,
            "max_update_tokens": self.max_update_tokens,
            "configured_debug_repeat": self.debug_repeat,
            "debug_repeat": self.last_debug_repeat,
            "update_count": self.update_count,
            "total_wire_bytes": self.total_wire_bytes,
            "transport": self.client.summary(),
        }
