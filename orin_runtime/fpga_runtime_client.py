from __future__ import annotations

import socket
import time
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


def _new_transport_accumulator() -> dict[str, int]:
    return {
        "request_count": 0,
        "ok_count": 0,
        "error_count": 0,
        "request_frame_bytes": 0,
        "response_frame_bytes": 0,
        "total_wire_bytes": 0,
        "wall_time_us": 0,
        "board_avg_total_time_us": 0,
        "board_avg_hw_time_us": 0,
        "board_avg_non_hw_overhead_us": 0,
        "estimated_host_network_overhead_us": 0,
    }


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
        self.last_wall_time_us: int | None = None
        self.last_request_bytes: int | None = None
        self.last_response_bytes: int | None = None
        self._transport_total = _new_transport_accumulator()
        self._transport_by_opcode: dict[str, dict[str, int]] = {}

    def request(self, opcode: FpgaOpcode, payload: bytes = b"", flags: int = 0) -> FpgaResponse:
        request_id = uuid.uuid4().int & 0xFFFFFFFFFFFFFFFF
        frame = pack_request(request_id, opcode, payload, flags)

        start_ns = time.perf_counter_ns()
        with socket.create_connection((self.host, self.port), timeout=self.timeout) as sock:
            sock.settimeout(self.timeout)
            sock.setsockopt(socket.IPPROTO_TCP, socket.TCP_NODELAY, 1)
            _send_all(sock, frame)
            response_header = _recv_exact(sock, RESPONSE_HEADER.size)
            response_id, status, payload_bytes, avg_hw_time_us, avg_total_time_us = unpack_response_header(
                response_header
            )
            response_payload = _recv_exact(sock, payload_bytes)
        wall_time_us = (time.perf_counter_ns() - start_ns) // 1000

        if response_id != request_id:
            raise RuntimeError(f"FPGA request id mismatch: {response_id} != {request_id}")

        self.last_hw_time_us = avg_hw_time_us
        self.last_total_time_us = avg_total_time_us
        self.last_wall_time_us = wall_time_us
        self.last_request_bytes = len(frame)
        self.last_response_bytes = RESPONSE_HEADER.size + payload_bytes
        request_frame_bytes = len(frame)
        response_frame_bytes = RESPONSE_HEADER.size + payload_bytes
        total_wire_bytes = request_frame_bytes + response_frame_bytes
        board_avg_non_hw_overhead_us = max(0, int(avg_total_time_us) - int(avg_hw_time_us))
        estimated_host_network_overhead_us = max(0, int(wall_time_us) - int(avg_total_time_us))
        self._accumulate_transport(
            self._transport_total,
            status=status,
            request_frame_bytes=request_frame_bytes,
            response_frame_bytes=response_frame_bytes,
            total_wire_bytes=total_wire_bytes,
            wall_time_us=int(wall_time_us),
            board_avg_total_time_us=int(avg_total_time_us),
            board_avg_hw_time_us=int(avg_hw_time_us),
            board_avg_non_hw_overhead_us=board_avg_non_hw_overhead_us,
            estimated_host_network_overhead_us=estimated_host_network_overhead_us,
        )
        opcode_accumulator = self._transport_by_opcode.setdefault(
            opcode.name, _new_transport_accumulator()
        )
        self._accumulate_transport(
            opcode_accumulator,
            status=status,
            request_frame_bytes=request_frame_bytes,
            response_frame_bytes=response_frame_bytes,
            total_wire_bytes=total_wire_bytes,
            wall_time_us=int(wall_time_us),
            board_avg_total_time_us=int(avg_total_time_us),
            board_avg_hw_time_us=int(avg_hw_time_us),
            board_avg_non_hw_overhead_us=board_avg_non_hw_overhead_us,
            estimated_host_network_overhead_us=estimated_host_network_overhead_us,
        )
        return FpgaResponse(response_id, status, response_payload, avg_hw_time_us, avg_total_time_us)

    @staticmethod
    def _accumulate_transport(
        accumulator: dict[str, int],
        *,
        status: FpgaStatus,
        request_frame_bytes: int,
        response_frame_bytes: int,
        total_wire_bytes: int,
        wall_time_us: int,
        board_avg_total_time_us: int,
        board_avg_hw_time_us: int,
        board_avg_non_hw_overhead_us: int,
        estimated_host_network_overhead_us: int,
    ) -> None:
        accumulator["request_count"] += 1
        if status == FpgaStatus.OK:
            accumulator["ok_count"] += 1
        else:
            accumulator["error_count"] += 1
        accumulator["request_frame_bytes"] += request_frame_bytes
        accumulator["response_frame_bytes"] += response_frame_bytes
        accumulator["total_wire_bytes"] += total_wire_bytes
        accumulator["wall_time_us"] += wall_time_us
        accumulator["board_avg_total_time_us"] = board_avg_total_time_us
        accumulator["board_avg_hw_time_us"] = board_avg_hw_time_us
        accumulator["board_avg_non_hw_overhead_us"] = board_avg_non_hw_overhead_us
        accumulator["estimated_host_network_overhead_us"] += estimated_host_network_overhead_us

    @staticmethod
    def _format_accumulator(accumulator: dict[str, int]) -> dict[str, int | float]:
        request_count = accumulator["request_count"]
        request_bytes = accumulator["request_frame_bytes"]
        response_bytes = accumulator["response_frame_bytes"]
        total_wire_bytes = accumulator["total_wire_bytes"]
        wall_time_us = accumulator["wall_time_us"]
        avg_board_total_time_us = accumulator["board_avg_total_time_us"]
        avg_hw_time_us = accumulator["board_avg_hw_time_us"]
        avg_board_non_hw_overhead_us = accumulator["board_avg_non_hw_overhead_us"]
        return {
            "board_timing_source": "ps_running_average",
            "request_count": request_count,
            "ok_count": accumulator["ok_count"],
            "error_count": accumulator["error_count"],
            "request_frame_bytes": request_bytes,
            "response_frame_bytes": response_bytes,
            "total_wire_bytes": total_wire_bytes,
            "wall_time_ms": round(wall_time_us / 1000.0, 3),
            "avg_hw_time_us": avg_hw_time_us,
            "avg_hw_time_ms": round(avg_hw_time_us / 1000.0, 6),
            "avg_board_total_time_us": avg_board_total_time_us,
            "avg_board_total_time_ms": round(avg_board_total_time_us / 1000.0, 6),
            "avg_board_non_hw_overhead_us": avg_board_non_hw_overhead_us,
            "avg_board_non_hw_overhead_ms": round(avg_board_non_hw_overhead_us / 1000.0, 6),
            "effective_wire_mbps": round((total_wire_bytes * 8) / wall_time_us, 3) if wall_time_us > 0 else 0.0,
        }

    def summary(self, include_requests: bool = False) -> dict[str, object]:
        by_opcode = {
            opcode: self._format_accumulator(accumulator)
            for opcode, accumulator in sorted(self._transport_by_opcode.items())
        }
        total = self._format_accumulator(self._transport_total)
        timed_accumulators = [
            accumulator
            for opcode, accumulator in self._transport_by_opcode.items()
            if opcode != "PING" and accumulator["request_count"] > 0
        ]
        timed_request_count = sum(item["request_count"] for item in timed_accumulators)
        if timed_request_count > 0:
            avg_hw_time_us = sum(
                item["board_avg_hw_time_us"] * item["request_count"] for item in timed_accumulators
            ) / timed_request_count
            avg_board_total_time_us = sum(
                item["board_avg_total_time_us"] * item["request_count"] for item in timed_accumulators
            ) / timed_request_count
            avg_board_non_hw_overhead_us = max(0.0, avg_board_total_time_us - avg_hw_time_us)
            total["timed_request_count"] = timed_request_count
            total["avg_hw_time_us"] = round(avg_hw_time_us, 3)
            total["avg_hw_time_ms"] = round(avg_hw_time_us / 1000.0, 6)
            total["avg_board_total_time_us"] = round(avg_board_total_time_us, 3)
            total["avg_board_total_time_ms"] = round(avg_board_total_time_us / 1000.0, 6)
            total["avg_board_non_hw_overhead_us"] = round(avg_board_non_hw_overhead_us, 3)
            total["avg_board_non_hw_overhead_ms"] = round(avg_board_non_hw_overhead_us / 1000.0, 6)
        return {
            "endpoint": f"{self.host}:{self.port}",
            "request_detail_recording": "disabled",
            "wire_timing_note": "response header carries PS-side running averages, not per-call timing records",
            "total": total,
            "by_opcode": by_opcode,
        }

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

    def run_embedding_raw(self, payload: bytes) -> bytes:
        response = self.request(FpgaOpcode.RUN_EMBEDDING, payload)
        if response.status != FpgaStatus.OK:
            message = response.payload.decode("utf-8", errors="replace") if response.payload else response.status.name
            raise RuntimeError(f"FPGA embedding failed: {message}")
        return response.payload

    def run_qkv_projection_raw(self, payload: bytes) -> bytes:
        response = self.request(FpgaOpcode.RUN_QKV_PROJECTION, payload)
        if response.status != FpgaStatus.OK:
            message = response.payload.decode("utf-8", errors="replace") if response.payload else response.status.name
            raise RuntimeError(f"FPGA QKV projection failed: {message}")
        return response.payload

    def run_rope_raw(self, payload: bytes) -> bytes:
        response = self.request(FpgaOpcode.RUN_ROPE, payload)
        if response.status != FpgaStatus.OK:
            message = response.payload.decode("utf-8", errors="replace") if response.payload else response.status.name
            raise RuntimeError(f"FPGA RoPE failed: {message}")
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

    def run_qk_softmax_raw(self, payload: bytes) -> bytes:
        response = self.request(FpgaOpcode.RUN_QK_SOFTMAX, payload)
        if response.status != FpgaStatus.OK:
            message = response.payload.decode("utf-8", errors="replace") if response.payload else response.status.name
            raise RuntimeError(f"FPGA QK softmax failed: {message}")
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
