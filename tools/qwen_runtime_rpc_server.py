#!/usr/bin/env python3
"""Local OFQWNRQ1 runtime server for RMSNorm and KV/GQA protocol tests."""

from __future__ import annotations

import argparse
import socket
import struct
import sys
import time

import numpy as np


REQUEST_MAGIC = b"OFQWNRQ1"
RESPONSE_MAGIC = b"OFQWNRP1"
REQUEST_HEADER = struct.Struct("<8sQIIII")
RESPONSE_HEADER = struct.Struct("<8sQIIII")
RMSNORM_PAYLOAD_HEADER = struct.Struct("<IIIII")
KV_GQA_PAYLOAD_HEADER = struct.Struct("<IIIIII")
KV_GQA_RESPONSE_PAYLOAD_HEADER = struct.Struct("<II")
CHUNK_SIZE = 1024 * 1024

OP_PING = 0
OP_RUN_RMSNORM = 1
OP_RUN_KV_CACHE_UPDATE = 13
STATUS_OK = 0
STATUS_ERROR = 1
STATUS_BAD_REQUEST = 2
STATUS_UNSUPPORTED = 3
KV_GQA_FLAG_RESET_SESSION = 1
KV_GQA_FLAG_DEBUG_REPEAT = 2
KV_GQA_LAYERS = 24
KV_GQA_KV_HEADS = 2
KV_GQA_Q_HEADS = 14
KV_GQA_HEAD_DIM = 64


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Serve framework RMSNorm and KV/GQA requests over TCP.")
    parser.add_argument("--host", default="0.0.0.0")
    parser.add_argument("--port", type=int, default=50052)
    parser.add_argument("--once", action="store_true", help="Handle one request and exit.")
    parser.add_argument("--hidden-size", type=int, default=896)
    parser.add_argument("--max-rows", type=int, default=36)
    parser.add_argument("--kv-max-seq", type=int, default=2048)
    return parser.parse_args()


def send_all(sock: socket.socket, data: bytes | memoryview) -> None:
    view = memoryview(data)
    while view:
        sent = sock.send(view)
        if sent == 0:
            raise RuntimeError("socket connection broken")
        view = view[sent:]


def recv_exact(sock: socket.socket, byte_count: int) -> bytes:
    chunks: list[bytes] = []
    remaining = byte_count
    while remaining:
        chunk = sock.recv(min(CHUNK_SIZE, remaining))
        if not chunk:
            raise RuntimeError("socket connection closed")
        chunks.append(chunk)
        remaining -= len(chunk)
    return b"".join(chunks)


def bf16_uint16_to_float32(array: np.ndarray) -> np.ndarray:
    words = np.ascontiguousarray(array.astype(np.uint16, copy=False))
    return (words.astype(np.uint32) << 16).view(np.float32)


def float32_to_bf16_uint16(array: np.ndarray) -> np.ndarray:
    values = np.ascontiguousarray(array.astype(np.float32, copy=False))
    bits = values.view(np.uint32)
    lsb = (bits >> 16) & 1
    rounded = bits + np.uint32(0x7FFF) + lsb
    return ((rounded >> 16).astype(np.uint16)).astype("<u2", copy=False)


def u32_bits_to_float32(value: int) -> float:
    return float(np.asarray([value], dtype="<u4").view("<f4")[0])


def rmsnorm_numpy(
    input_words: np.ndarray,
    weight_words: np.ndarray,
    row_count: int,
    hidden_size: int,
    eps: float,
) -> np.ndarray:
    hidden = bf16_uint16_to_float32(input_words).reshape((row_count, hidden_size))
    weight = bf16_uint16_to_float32(weight_words).reshape((hidden_size,))
    variance = np.mean(hidden * hidden, axis=-1, keepdims=True)
    output = hidden * (1.0 / np.sqrt(variance + np.float32(eps))) * weight
    return float32_to_bf16_uint16(output).reshape(-1)


def make_response(request_id: int, status: int, payload: bytes, hw_us: int = 0, total_us: int = 0) -> bytes:
    header = RESPONSE_HEADER.pack(RESPONSE_MAGIC, request_id, status, len(payload), hw_us, total_us)
    return header + payload


def handle_rmsnorm(payload: bytes, hidden_size: int, max_rows: int) -> tuple[bytes, int]:
    if len(payload) < RMSNORM_PAYLOAD_HEADER.size:
        raise ValueError("RMSNorm payload too small")
    row_count, req_hidden_size, eps_bits, input_bytes, weight_bytes = RMSNORM_PAYLOAD_HEADER.unpack(
        payload[: RMSNORM_PAYLOAD_HEADER.size]
    )
    if row_count < 1 or row_count > max_rows:
        raise ValueError(f"row_count {row_count} is outside 1..{max_rows}")
    if req_hidden_size != hidden_size:
        raise ValueError(f"hidden_size {req_hidden_size} does not match expected {hidden_size}")
    if input_bytes != row_count * hidden_size * 2:
        raise ValueError("input_bytes mismatch")
    if weight_bytes != hidden_size * 2:
        raise ValueError("weight_bytes mismatch")
    expected_payload_bytes = RMSNORM_PAYLOAD_HEADER.size + input_bytes + weight_bytes
    if len(payload) != expected_payload_bytes:
        raise ValueError("payload_bytes mismatch")

    input_start = RMSNORM_PAYLOAD_HEADER.size
    weight_start = input_start + input_bytes
    input_words = np.frombuffer(payload[input_start:weight_start], dtype="<u2")
    weight_words = np.frombuffer(payload[weight_start:], dtype="<u2")

    hw_start = time.perf_counter()
    output_words = rmsnorm_numpy(input_words, weight_words, row_count, hidden_size, u32_bits_to_float32(eps_bits))
    hw_us = int((time.perf_counter() - hw_start) * 1_000_000)
    return output_words.tobytes(), hw_us


class KvGqaState:
    def __init__(self, max_seq: int) -> None:
        self.max_seq = max_seq
        self.keys = np.zeros((KV_GQA_LAYERS, KV_GQA_KV_HEADS, max_seq, KV_GQA_HEAD_DIM), dtype="<u2")
        self.values = np.zeros_like(self.keys)

    def handle_update(self, payload: bytes) -> tuple[bytes, int]:
        if len(payload) < KV_GQA_PAYLOAD_HEADER.size:
            raise ValueError("KV/GQA payload too small")
        layer_id, start_pos, token_count, k_bytes, v_bytes, flags = KV_GQA_PAYLOAD_HEADER.unpack(
            payload[: KV_GQA_PAYLOAD_HEADER.size]
        )
        if layer_id >= KV_GQA_LAYERS:
            raise ValueError("KV/GQA layer_id outside supported range")
        if token_count < 1 or start_pos + token_count > self.max_seq:
            raise ValueError("KV/GQA token range outside supported range")

        expected_bytes = KV_GQA_KV_HEADS * token_count * KV_GQA_HEAD_DIM * 2
        if k_bytes != expected_bytes or v_bytes != expected_bytes:
            raise ValueError("KV/GQA K/V byte count mismatch")
        if len(payload) != KV_GQA_PAYLOAD_HEADER.size + k_bytes + v_bytes:
            raise ValueError("KV/GQA payload_bytes mismatch")
        if (flags & KV_GQA_FLAG_RESET_SESSION) and start_pos != 0:
            raise ValueError("KV/GQA RESET_SESSION requires start_pos=0")

        k_start = KV_GQA_PAYLOAD_HEADER.size
        v_start = k_start + k_bytes
        key_words = np.frombuffer(payload[k_start:v_start], dtype="<u2").reshape(
            KV_GQA_KV_HEADS, token_count, KV_GQA_HEAD_DIM
        )
        value_words = np.frombuffer(payload[v_start:], dtype="<u2").reshape(
            KV_GQA_KV_HEADS, token_count, KV_GQA_HEAD_DIM
        )

        hw_start = time.perf_counter()
        if flags & KV_GQA_FLAG_RESET_SESSION:
            self.keys[layer_id].fill(0)
            self.values[layer_id].fill(0)
        cache_len = start_pos + token_count
        self.keys[layer_id, :, start_pos:cache_len, :] = key_words
        self.values[layer_id, :, start_pos:cache_len, :] = value_words

        debug_payload = b""
        if flags & KV_GQA_FLAG_DEBUG_REPEAT:
            repeated_key = np.repeat(self.keys[layer_id, :, :cache_len, :], 7, axis=0)
            repeated_value = np.repeat(self.values[layer_id, :, :cache_len, :], 7, axis=0)
            if repeated_key.shape[0] != KV_GQA_Q_HEADS:
                raise ValueError("KV/GQA repeat head count mismatch")
            debug_payload = repeated_key.astype("<u2", copy=False).tobytes() + repeated_value.astype(
                "<u2", copy=False
            ).tobytes()
        hw_us = int((time.perf_counter() - hw_start) * 1_000_000)
        response_header = KV_GQA_RESPONSE_PAYLOAD_HEADER.pack(cache_len, len(debug_payload))
        return response_header + debug_payload, hw_us


def handle_connection(
    conn: socket.socket,
    peer: tuple[str, int],
    hidden_size: int,
    max_rows: int,
    kv_state: KvGqaState,
) -> None:
    total_start = time.perf_counter()
    header_raw = recv_exact(conn, REQUEST_HEADER.size)
    magic, request_id, opcode, flags, payload_bytes, reserved0 = REQUEST_HEADER.unpack(header_raw)
    del flags, reserved0
    payload = recv_exact(conn, int(payload_bytes))

    try:
        if magic != REQUEST_MAGIC:
            raise ValueError(f"bad request magic: {magic!r}")
        if opcode == OP_PING:
            send_all(conn, make_response(request_id, STATUS_OK, b""))
            print(f"handled runtime ping {request_id:016x} from {peer[0]}:{peer[1]}")
            return
        if opcode == OP_RUN_KV_CACHE_UPDATE:
            output_payload, hw_us = kv_state.handle_update(payload)
            total_us = int((time.perf_counter() - total_start) * 1_000_000)
            send_all(conn, make_response(request_id, STATUS_OK, output_payload, hw_us, total_us))
            print(f"handled runtime kv_gqa {request_id:016x} from {peer[0]}:{peer[1]}")
            return
        if opcode != OP_RUN_RMSNORM:
            send_all(conn, make_response(request_id, STATUS_UNSUPPORTED, b"unsupported opcode"))
            return

        output_payload, hw_us = handle_rmsnorm(payload, hidden_size, max_rows)
        total_us = int((time.perf_counter() - total_start) * 1_000_000)
        send_all(conn, make_response(request_id, STATUS_OK, output_payload, hw_us, total_us))
        print(f"handled runtime rmsnorm {request_id:016x} from {peer[0]}:{peer[1]}")
    except Exception as exc:  # noqa: BLE001
        message = str(exc).encode("utf-8", errors="replace")
        total_us = int((time.perf_counter() - total_start) * 1_000_000)
        send_all(conn, make_response(request_id, STATUS_BAD_REQUEST if message else STATUS_ERROR, message, 0, total_us))
        raise


def main() -> None:
    args = parse_args()
    kv_state = KvGqaState(args.kv_max_seq)
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as server:
        server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        server.bind((args.host, args.port))
        server.listen(8)
        print(f"Qwen runtime RPC server listening on {args.host}:{args.port}")
        while True:
            conn, peer = server.accept()
            with conn:
                try:
                    handle_connection(conn, peer, args.hidden_size, args.max_rows, kv_state)
                except Exception as exc:  # noqa: BLE001
                    print(f"ERROR while handling {peer[0]}:{peer[1]}: {exc}", file=sys.stderr)
                    if args.once:
                        raise
            if args.once:
                break


if __name__ == "__main__":
    main()
