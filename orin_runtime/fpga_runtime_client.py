from __future__ import annotations

import socket
import time
import uuid
import json

try:
    from .protocol import (
        DEFAULT_PORT,
        FpgaOpcode,
        FpgaResponse,
        FpgaStatus,
        RUN_GENERATE_FLAG_DEBUG_TRACE,
        RUN_GENERATE_FLAG_DISABLE_PL_KV_DIRECT,
        RUN_GENERATE_TRACE_MODULE_NAMES,
        RESPONSE_HEADER,
        pack_run_generate_payload,
        pack_request,
        unpack_run_generate_response_payload,
        unpack_response_header,
    )
except ImportError:
    from protocol import (
        DEFAULT_PORT,
        FpgaOpcode,
        FpgaResponse,
        FpgaStatus,
        RUN_GENERATE_FLAG_DEBUG_TRACE,
        RUN_GENERATE_FLAG_DISABLE_PL_KV_DIRECT,
        RUN_GENERATE_TRACE_MODULE_NAMES,
        RESPONSE_HEADER,
        pack_run_generate_payload,
        pack_request,
        unpack_run_generate_response_payload,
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
            try:
                response_header = _recv_exact(sock, RESPONSE_HEADER.size)
            except socket.timeout as exc:
                elapsed_ms = (time.perf_counter_ns() - start_ns) / 1_000_000.0
                raise TimeoutError(
                    f"FPGA {opcode.name} response header timed out after {elapsed_ms:.3f} ms "
                    f"(timeout={self.timeout}s, request_payload_bytes={len(payload)}, "
                    f"request_frame_bytes={len(frame)}, flags=0x{flags:08x}, "
                    f"endpoint={self.host}:{self.port})"
                ) from exc
            response_id, status, payload_bytes, avg_hw_time_us, avg_total_time_us = unpack_response_header(
                response_header
            )
            try:
                response_payload = _recv_exact(sock, payload_bytes)
            except socket.timeout as exc:
                elapsed_ms = (time.perf_counter_ns() - start_ns) / 1_000_000.0
                raise TimeoutError(
                    f"FPGA {opcode.name} response payload timed out after {elapsed_ms:.3f} ms "
                    f"(timeout={self.timeout}s, response_status={status.name}, "
                    f"expected_payload_bytes={payload_bytes}, avg_hw_time_us={avg_hw_time_us}, "
                    f"avg_total_time_us={avg_total_time_us}, request_payload_bytes={len(payload)}, "
                    f"request_frame_bytes={len(frame)}, flags=0x{flags:08x}, "
                    f"endpoint={self.host}:{self.port})"
                ) from exc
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

    @staticmethod
    def _decode_json_payload(payload: bytes) -> dict[str, object]:
        if not payload:
            return {}
        return json.loads(payload.decode("utf-8", errors="replace"))

    def sd_weight_status(self) -> dict[str, object]:
        response = self.request(FpgaOpcode.SD_WEIGHT_STATUS)
        data = self._decode_json_payload(response.payload)
        if response.status != FpgaStatus.OK:
            raise RuntimeError(f"FPGA SD weight status failed: {response.status.name} {data}")
        return data

    def _wait_for_sd_status(
        self,
        expected_key: str,
        expected_value: object,
        *,
        poll_seconds: float = 5.0,
    ) -> dict[str, object]:
        deadline = time.monotonic() + max(0.0, self.timeout)
        last_error: str | None = None
        while time.monotonic() <= deadline:
            try:
                probe = FpgaRuntimeClient(self.host, self.port, min(10.0, self.timeout))
                data = probe.sd_weight_status()
                if data.get(expected_key) == expected_value:
                    return data
                last_error = f"{expected_key}={data.get(expected_key)!r}, expected {expected_value!r}"
            except (ConnectionResetError, BrokenPipeError, TimeoutError, OSError, RuntimeError) as exc:
                last_error = str(exc)
            time.sleep(poll_seconds)
        raise TimeoutError(
            f"board did not report {expected_key}={expected_value!r} within {self.timeout:.1f}s; last_error={last_error}"
        )

    def sd_weight_load_shared(self) -> dict[str, object]:
        current = self.sd_weight_status()
        if current.get("shared_loaded") == 1:
            current["load_shared_skipped"] = 1
            return current
        try:
            response = self.request(FpgaOpcode.SD_WEIGHT_LOAD_SHARED)
        except (ConnectionResetError, BrokenPipeError, TimeoutError, OSError, RuntimeError) as exc:
            data = self._wait_for_sd_status("shared_loaded", 1)
            data["load_shared_response_lost"] = 1
            data["transport_error"] = str(exc)
            return data
        data = self._decode_json_payload(response.payload)
        if response.status != FpgaStatus.OK:
            raise RuntimeError(f"FPGA SD shared weight load failed: {response.status.name} {data}")
        return data

    def sd_weight_preload_all(self) -> dict[str, object]:
        current = self.sd_weight_status()
        if current.get("all_preloaded") == 1:
            current["preload_all_skipped"] = 1
            return current
        self.sd_weight_load_shared()
        for layer_id in range(24):
            self.sd_weight_preload_layer(layer_id)
        self.sd_weight_preload_final()
        self.sd_weight_preload_rope()
        data = self.sd_weight_status()
        if data.get("all_preloaded") != 1:
            raise RuntimeError(f"FPGA SD full weight preload did not complete: {data}")
        return data

    def sd_weight_preload_layer(self, layer_id: int) -> dict[str, object]:
        response = self.request(
            FpgaOpcode.SD_WEIGHT_PRELOAD_LAYER,
            int(layer_id).to_bytes(4, "little", signed=False),
        )
        data = self._decode_json_payload(response.payload)
        if response.status != FpgaStatus.OK:
            raise RuntimeError(f"FPGA SD layer {layer_id} preload failed: {response.status.name} {data}")
        return data

    def sd_weight_preload_final(self) -> dict[str, object]:
        response = self.request(FpgaOpcode.SD_WEIGHT_PRELOAD_FINAL)
        data = self._decode_json_payload(response.payload)
        if response.status != FpgaStatus.OK:
            raise RuntimeError(f"FPGA SD final norm preload failed: {response.status.name} {data}")
        return data

    def sd_weight_preload_rope(self) -> dict[str, object]:
        current = self.sd_weight_status()
        if current.get("rope_loaded") == 1:
            current["preload_rope_skipped"] = 1
            return current
        response = self.request(FpgaOpcode.SD_WEIGHT_PRELOAD_ROPE)
        data = self._decode_json_payload(response.payload)
        if response.status != FpgaStatus.OK:
            raise RuntimeError(f"FPGA SD RoPE table preload failed: {response.status.name} {data}")
        return data

    def sd_weight_clear_cache(self) -> dict[str, object]:
        response = self.request(FpgaOpcode.SD_WEIGHT_CLEAR_CACHE)
        data = self._decode_json_payload(response.payload)
        if response.status != FpgaStatus.OK:
            raise RuntimeError(f"FPGA SD cache clear failed: {response.status.name} {data}")
        return data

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

    def run_layer(self, layer_id: int, payload: bytes, flags: int = 0) -> bytes:
        frame = layer_id.to_bytes(4, "little") + payload
        response = self.request(FpgaOpcode.RUN_QWEN_LAYER, frame, flags=flags)
        if response.status != FpgaStatus.OK:
            raise RuntimeError(f"FPGA layer request failed: {response.status.name}")
        return response.payload

    def run_qwen_layer_raw(self, payload: bytes, flags: int = 0) -> bytes:
        response = self.request(FpgaOpcode.RUN_QWEN_LAYER, payload, flags=flags)
        if response.status != FpgaStatus.OK:
            message = response.payload.decode("utf-8", errors="replace") if response.payload else response.status.name
            raise RuntimeError(f"FPGA layer request failed: {message}")
        return response.payload

    def run_qwen_full_layer_raw(self, payload: bytes, flags: int = 0) -> bytes:
        response = self.request(FpgaOpcode.RUN_QWEN_FULL_LAYER, payload, flags=flags)
        if response.status != FpgaStatus.OK:
            message = response.payload.decode("utf-8", errors="replace") if response.payload else response.status.name
            raise RuntimeError(f"FPGA full-layer request failed: {message}")
        return response.payload

    def run_generate(
        self,
        prompt_ids: list[int] | tuple[int, ...],
        max_new_tokens: int,
        stop_token_id: int = 0xFFFFFFFF,
        flags: int = 1,
        debug_trace: bool = False,
        disable_pl_kv_direct: bool = False,
    ) -> dict[str, object]:
        if debug_trace:
            flags |= RUN_GENERATE_FLAG_DEBUG_TRACE
        if disable_pl_kv_direct:
            flags |= RUN_GENERATE_FLAG_DISABLE_PL_KV_DIRECT
        payload = pack_run_generate_payload(
            prompt_ids,
            max_new_tokens,
            stop_token_id=stop_token_id,
            flags=flags,
        )
        response = self.request(FpgaOpcode.RUN_GENERATE, payload)
        if response.status != FpgaStatus.OK:
            try:
                parsed = unpack_run_generate_response_payload(response.payload)
                message = (
                    f"state={parsed.state} prompt_len={parsed.prompt_len} "
                    f"generated_len={parsed.generated_len} cache_len={parsed.cache_len} "
                    f"error_layer={parsed.error_layer} error_state={parsed.error_state}"
                )
                if parsed.debug_trace is not None:
                    message += (
                        f" step_count={parsed.debug_trace.step_count} "
                        f"last_state={parsed.debug_trace.last_state} "
                        f"last_layer={parsed.debug_trace.last_layer} "
                        f"last_token={parsed.debug_trace.last_token} "
                        f"last_selected_token={parsed.debug_trace.last_selected_token} "
                        f"state_count={list(parsed.debug_trace.state_count)} "
                        f"state_time_us={list(parsed.debug_trace.state_time_us)}"
                    )
            except Exception:
                message = response.payload.decode("utf-8", errors="replace") if response.payload else response.status.name
            raise RuntimeError(
                f"FPGA RUN_GENERATE failed: {response.status.name} {message}"
            )
        parsed = unpack_run_generate_response_payload(response.payload)
        trace = None
        if parsed.debug_trace is not None:
            trace = {
                "step_count": parsed.debug_trace.step_count,
                "last_state": parsed.debug_trace.last_state,
                "last_layer": parsed.debug_trace.last_layer,
                "last_token": parsed.debug_trace.last_token,
                "last_selected_token": parsed.debug_trace.last_selected_token,
                "state_count": list(parsed.debug_trace.state_count),
                "state_time_us": list(parsed.debug_trace.state_time_us),
            }
            if parsed.debug_trace.module_count and parsed.debug_trace.module_time_us:
                module_perf = []
                for index, (count, total_us) in enumerate(
                    zip(parsed.debug_trace.module_count, parsed.debug_trace.module_time_us)
                ):
                    if count == 0:
                        continue
                    name = (
                        RUN_GENERATE_TRACE_MODULE_NAMES[index]
                        if index < len(RUN_GENERATE_TRACE_MODULE_NAMES)
                        else f"module_{index}"
                    )
                    module_perf.append(
                        {
                            "name": name,
                            "count": count,
                            "total_time_us": total_us,
                            "total_time_ms": round(total_us / 1000.0, 6),
                            "avg_time_us": round(total_us / count, 3),
                            "avg_time_ms": round((total_us / count) / 1000.0, 6),
                        }
                    )
                module_perf.sort(key=lambda item: item["total_time_us"], reverse=True)
                trace["module_count"] = list(parsed.debug_trace.module_count)
                trace["module_time_us"] = list(parsed.debug_trace.module_time_us)
                trace["module_perf"] = module_perf
        return {
            "state": parsed.state,
            "prompt_len": parsed.prompt_len,
            "generated_len": parsed.generated_len,
            "cache_len": parsed.cache_len,
            "error_layer": parsed.error_layer,
            "error_state": parsed.error_state,
            "output_bytes": parsed.output_bytes,
            "generated_tokens": list(parsed.generated_tokens),
            "hw_time_us": response.hw_time_us,
            "total_time_us": response.total_time_us,
            "kv_path": "compact_shadow" if disable_pl_kv_direct else "pl_direct",
            "debug_trace": trace,
        }
