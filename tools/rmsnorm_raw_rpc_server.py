#!/usr/bin/env python3
"""Raw TCP RMSNorm server used to test the AXU9EGB board protocol locally."""

from __future__ import annotations

import argparse
import socket
import struct
import sys
import time

import numpy as np


REQUEST_MAGIC = b"OFRMSRQ1"
RESPONSE_MAGIC = b"OFRMSRP1"
REQUEST_HEADER = struct.Struct("<8sQIIIIII")
RESPONSE_HEADER = struct.Struct("<8sQIIII")
CHUNK_SIZE = 1024 * 1024


def parse_args() -> argparse.Namespace:
    parser = argparse.ArgumentParser(description="Serve raw BF16 RMSNorm requests over TCP.")
    parser.add_argument("--host", default="0.0.0.0")
    parser.add_argument("--port", type=int, default=50052)
    parser.add_argument("--once", action="store_true", help="Handle one request and exit.")
    parser.add_argument("--hidden-size", type=int, default=896)
    parser.add_argument("--max-rows", type=int, default=36)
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


def rmsnorm_numpy(input_words: np.ndarray, weight_words: np.ndarray, row_count: int, hidden_size: int, eps: float) -> np.ndarray:
    hidden = bf16_uint16_to_float32(input_words).reshape((row_count, hidden_size))
    weight = bf16_uint16_to_float32(weight_words).reshape((hidden_size,))
    variance = np.mean(hidden * hidden, axis=-1, keepdims=True)
    output = hidden * (1.0 / np.sqrt(variance + np.float32(eps))) * weight
    return float32_to_bf16_uint16(output).reshape(-1)


def make_response(request_id: int, status: int, payload: bytes, hw_us: int = 0, total_us: int = 0) -> bytes:
    header = RESPONSE_HEADER.pack(RESPONSE_MAGIC, request_id, status, len(payload), hw_us, total_us)
    return header + payload


def handle_connection(conn: socket.socket, peer: tuple[str, int], hidden_size: int, max_rows: int) -> None:
    total_start = time.perf_counter()
    header_raw = recv_exact(conn, REQUEST_HEADER.size)
    magic, request_id, row_count, req_hidden_size, eps_bits, input_bytes, weight_bytes, flags = REQUEST_HEADER.unpack(
        header_raw
    )
    del flags

    try:
        if magic != REQUEST_MAGIC:
            raise ValueError(f"bad request magic: {magic!r}")
        if row_count < 1 or row_count > max_rows:
            raise ValueError(f"row_count {row_count} is outside 1..{max_rows}")
        if req_hidden_size != hidden_size:
            raise ValueError(f"hidden_size {req_hidden_size} does not match expected {hidden_size}")
        if input_bytes != row_count * hidden_size * 2:
            raise ValueError(f"input_bytes {input_bytes} does not match row_count*hidden_size*2")
        if weight_bytes != hidden_size * 2:
            raise ValueError(f"weight_bytes {weight_bytes} does not match hidden_size*2")

        input_payload = recv_exact(conn, int(input_bytes))
        weight_payload = recv_exact(conn, int(weight_bytes))
        input_words = np.frombuffer(input_payload, dtype="<u2")
        weight_words = np.frombuffer(weight_payload, dtype="<u2")

        hw_start = time.perf_counter()
        output_words = rmsnorm_numpy(input_words, weight_words, row_count, hidden_size, u32_bits_to_float32(eps_bits))
        hw_us = int((time.perf_counter() - hw_start) * 1_000_000)
        total_us = int((time.perf_counter() - total_start) * 1_000_000)
        send_all(conn, make_response(request_id, 0, output_words.tobytes(), hw_us, total_us))
        print(f"handled raw rmsnorm request {request_id:016x} from {peer[0]}:{peer[1]} rows={row_count}")
    except Exception as exc:  # noqa: BLE001
        message = str(exc).encode("utf-8", errors="replace")
        total_us = int((time.perf_counter() - total_start) * 1_000_000)
        send_all(conn, make_response(request_id, 1, message, 0, total_us))
        raise


def main() -> None:
    args = parse_args()
    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as server:
        server.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        server.bind((args.host, args.port))
        server.listen(8)
        print(f"Raw RMSNorm RPC server listening on {args.host}:{args.port}")
        while True:
            conn, peer = server.accept()
            with conn:
                try:
                    handle_connection(conn, peer, args.hidden_size, args.max_rows)
                except Exception as exc:  # noqa: BLE001
                    print(f"ERROR while handling {peer[0]}:{peer[1]}: {exc}", file=sys.stderr)
                    if args.once:
                        raise
            if args.once:
                break


if __name__ == "__main__":
    main()
