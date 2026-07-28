from __future__ import annotations

import socket
import uuid

try:
    from .protocol import (
        DEFAULT_PORT,
        FpgaOpcode,
        FpgaResponse,
        FpgaStatus,
        RESPONSE_HEADER,
        pack_request,
        unpack_response_header,
    )
except ImportError:
    from protocol import (
        DEFAULT_PORT,
        FpgaOpcode,
        FpgaResponse,
        FpgaStatus,
        RESPONSE_HEADER,
        pack_request,
        unpack_response_header,
    )


CHUNK_SIZE = 1024 * 1024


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


class FpgaRuntimeClient:
    def __init__(self, host: str, port: int = DEFAULT_PORT, timeout: float = 30.0) -> None:
        self.host = host
        self.port = port
        self.timeout = timeout
        self.last_hw_time_us: int | None = None
        self.last_total_time_us: int | None = None

    def request(self, opcode: FpgaOpcode, payload: bytes = b"", flags: int = 0) -> FpgaResponse:
        request_id = uuid.uuid4().int & 0xFFFFFFFFFFFFFFFF
        frame = pack_request(request_id, opcode, payload, flags)

        with socket.create_connection((self.host, self.port), timeout=self.timeout) as sock:
            sock.settimeout(self.timeout)
            sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            _send_all(sock, frame)
            response_header = _recv_exact(sock, RESPONSE_HEADER.size)
            response_id, status, payload_bytes, hw_time_us, total_time_us = unpack_response_header(response_header)
            response_payload = _recv_exact(sock, payload_bytes)

        if response_id != request_id:
            raise RuntimeError(f"FPGA request id mismatch: {response_id} != {request_id}")

        self.last_hw_time_us = hw_time_us
        self.last_total_time_us = total_time_us
        return FpgaResponse(response_id, status, response_payload, hw_time_us, total_time_us)

    def ping(self) -> None:
        response = self.request(FpgaOpcode.PING)
        if response.status != FpgaStatus.OK:
            raise RuntimeError(f"FPGA ping failed: {response.status.name}")

    def run_rmsnorm_raw(self, payload: bytes) -> bytes:
        response = self.request(FpgaOpcode.RUN_RMSNORM, payload)
        if response.status != FpgaStatus.OK:
            message = response.payload.decode("utf-8", errors="replace") if response.payload else response.status.name
            raise RuntimeError(f"FPGA RMSNorm failed: {message}")
        return response.payload

    def run_add_raw(self, payload: bytes) -> bytes:
        response = self.request(FpgaOpcode.RUN_ADD, payload)
        if response.status != FpgaStatus.OK:
            message = response.payload.decode("utf-8", errors="replace") if response.payload else response.status.name
            raise RuntimeError(f"FPGA residual add failed: {message}")
        return response.payload

    def run_qkv_projection_raw(self, payload: bytes) -> bytes:
        response = self.request(FpgaOpcode.RUN_QKV_PROJECTION, payload)
        if response.status != FpgaStatus.OK:
            message = response.payload.decode("utf-8", errors="replace") if response.payload else response.status.name
            raise RuntimeError(f"FPGA QKV projection failed: {message}")
        return response.payload

    def run_kv_cache_update_raw(self, payload: bytes) -> bytes:
        response = self.request(FpgaOpcode.RUN_KV_CACHE_UPDATE, payload)
        if response.status != FpgaStatus.OK:
            message = response.payload.decode("utf-8", errors="replace") if response.payload else response.status.name
            raise RuntimeError(f"FPGA KV/GQA update failed: {message}")
        return response.payload

    def run_lm_head_raw(self, payload: bytes) -> bytes:
        response = self.request(FpgaOpcode.RUN_LM_HEAD, payload)
        if response.status != FpgaStatus.OK:
            message = response.payload.decode("utf-8", errors="replace") if response.payload else response.status.name
            raise RuntimeError(f"FPGA LM_HEAD failed: {message}")
        return response.payload

    def run_attention_out_proj_raw(self, payload: bytes) -> bytes:
        response = self.request(FpgaOpcode.RUN_ATTENTION_OUT_PROJ, payload)
        if response.status != FpgaStatus.OK:
            message = response.payload.decode("utf-8", errors="replace") if response.payload else response.status.name
            raise RuntimeError(f"FPGA attention output projection failed: {message}")
        return response.payload

    def run_swiglu_mlp_raw(self, payload: bytes) -> bytes:
        response = self.request(FpgaOpcode.RUN_SWIGLU_MLP, payload)
        if response.status != FpgaStatus.OK:
            message = response.payload.decode("utf-8", errors="replace") if response.payload else response.status.name
            raise RuntimeError(f"FPGA SwiGLU MLP failed: {message}")
        return response.payload

    def run_layer(self, layer_id: int, payload: bytes) -> bytes:
        frame = layer_id.to_bytes(4, "little") + payload
        response = self.request(FpgaOpcode.RUN_QWEN_LAYER, frame)
        if response.status != FpgaStatus.OK:
            raise RuntimeError(f"FPGA layer request failed: {response.status.name}")
        return response.payload
