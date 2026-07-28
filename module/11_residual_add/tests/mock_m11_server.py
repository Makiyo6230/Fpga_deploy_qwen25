#!/usr/bin/env python3
"""Two-request host mock for validating the Module 11 raw TCP protocol."""

from __future__ import annotations

import argparse
import socket
import struct
import time


REQUEST = struct.Struct("<8sQIIIII")
RESPONSE = struct.Struct("<8sQIIII")


def bf16_to_float(word: int) -> float:
    return struct.unpack("<f", struct.pack("<I", word << 16))[0]


def float_to_bf16(value: float) -> int:
    bits = struct.unpack("<I", struct.pack("<f", value))[0]
    lsb = (bits >> 16) & 1
    return ((bits + 0x7FFF + lsb) >> 16) & 0xFFFF


def recv_exact(connection: socket.socket, size: int) -> bytes:
    data = bytearray()
    while len(data) < size:
        chunk = connection.recv(size - len(data))
        if not chunk:
            raise RuntimeError("connection closed")
        data.extend(chunk)
    return bytes(data)


def serve_request(connection: socket.socket) -> None:
    started = time.perf_counter_ns()
    header = REQUEST.unpack(recv_exact(connection, REQUEST.size))
    magic, request_id, token_count, hidden_size, bytes_a, bytes_b, _ = header
    if magic != b"OFM11RQ1" or hidden_size != 896 or bytes_a != bytes_b:
        message = b"bad mock request"
        connection.sendall(
            RESPONSE.pack(b"OFM11RP1", request_id, 1, len(message), 0, 0)
            + message
        )
        return

    residual = recv_exact(connection, bytes_a)
    attention = recv_exact(connection, bytes_b)
    count = token_count * hidden_size
    values_a = struct.unpack(f"<{count}H", residual)
    values_b = struct.unpack(f"<{count}H", attention)
    output = struct.pack(
        f"<{count}H",
        *(
            float_to_bf16(bf16_to_float(a) + bf16_to_float(b))
            for a, b in zip(values_a, values_b)
        ),
    )
    total_us = (time.perf_counter_ns() - started) // 1000
    connection.sendall(
        RESPONSE.pack(
            b"OFM11RP1", request_id, 0, len(output), 1, int(total_us)
        )
        + output
    )


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--host", default="192.168.8.128")
    parser.add_argument("--port", type=int, default=50053)
    parser.add_argument("--requests", type=int, default=2)
    args = parser.parse_args()

    with socket.socket(socket.AF_INET, socket.SOCK_STREAM) as listener:
        listener.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
        listener.bind((args.host, args.port))
        listener.listen(1)
        print(f"M11_MOCK_READY={args.host}:{args.port}", flush=True)
        for _ in range(args.requests):
            connection, _peer = listener.accept()
            with connection:
                serve_request(connection)
    print("M11_MOCK_DONE", flush=True)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
