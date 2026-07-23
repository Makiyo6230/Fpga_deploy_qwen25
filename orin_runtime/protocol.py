from __future__ import annotations

import enum
import struct
from dataclasses import dataclass


REQUEST_MAGIC = b"OFQWNRQ1"
RESPONSE_MAGIC = b"OFQWNRP1"
REQUEST_HEADER = struct.Struct("<8sQIIII")
RESPONSE_HEADER = struct.Struct("<8sQIIII")
RMSNORM_PAYLOAD_HEADER = struct.Struct("<IIIII")
DEFAULT_PORT = 50052


class FpgaOpcode(enum.IntEnum):
    PING = 0
    RUN_RMSNORM = 1
    RUN_LINEAR = 2
    RUN_ATTENTION = 3
    RUN_MLP = 4
    RUN_ADD = 5
    RUN_EMBEDDING = 10
    RUN_QKV_PROJECTION = 11
    RUN_ROPE = 12
    RUN_KV_CACHE_UPDATE = 13
    RUN_GQA_REPEAT = 14
    RUN_QK_SOFTMAX = 15
    RUN_ATTENTION_VALUE = 16
    RUN_ATTENTION_OUT_PROJ = 17
    RUN_SILU = 18
    RUN_SWIGLU_MLP = 19
    RUN_LM_HEAD = 20
    RUN_QWEN_LAYER = 100
    RUN_PREFILL_BLOCK = 101
    RUN_DECODE_ONE_TOKEN = 102


class FpgaStatus(enum.IntEnum):
    OK = 0
    ERROR = 1
    BAD_REQUEST = 2
    UNSUPPORTED = 3
    TIMEOUT = 4
    IP_NOT_READY = 5


@dataclass(frozen=True)
class FpgaResponse:
    request_id: int
    status: FpgaStatus
    payload: bytes
    hw_time_us: int
    total_time_us: int


def pack_request(request_id: int, opcode: FpgaOpcode, payload: bytes, flags: int = 0) -> bytes:
    header = REQUEST_HEADER.pack(
        REQUEST_MAGIC,
        request_id,
        int(opcode),
        flags,
        len(payload),
        0,
    )
    return header + payload


def unpack_response_header(data: bytes) -> tuple[int, FpgaStatus, int, int, int]:
    magic, request_id, status, payload_bytes, hw_time_us, total_time_us = RESPONSE_HEADER.unpack(data)
    if magic != RESPONSE_MAGIC:
        raise RuntimeError(f"bad FPGA response magic: {magic!r}")
    return request_id, FpgaStatus(status), payload_bytes, hw_time_us, total_time_us


def pack_rmsnorm_payload(
    row_count: int,
    hidden_size: int,
    eps_bits: int,
    input_payload: bytes,
    weight_payload: bytes,
) -> bytes:
    header = RMSNORM_PAYLOAD_HEADER.pack(
        row_count,
        hidden_size,
        eps_bits,
        len(input_payload),
        len(weight_payload),
    )
    return header + input_payload + weight_payload
