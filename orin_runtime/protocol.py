from __future__ import annotations

import enum
import struct
from dataclasses import dataclass


REQUEST_MAGIC = b"OFQWNRQ1"
RESPONSE_MAGIC = b"OFQWNRP1"
REQUEST_HEADER = struct.Struct("<8sQIIII")
# Response timing fields are PS-side running per-opcode averages. The wire
# header size stays fixed so performance telemetry does not add payload bytes.
RESPONSE_HEADER = struct.Struct("<8sQIIII")
RMSNORM_PAYLOAD_HEADER = struct.Struct("<IIIII")
KV_GQA_PAYLOAD_HEADER = struct.Struct("<IIIIII")
KV_GQA_RESPONSE_PAYLOAD_HEADER = struct.Struct("<II")
LM_HEAD_PAYLOAD_HEADER = struct.Struct("<IIIIIIIIQQ")
LM_HEAD_RESPONSE_PAYLOAD_HEADER = struct.Struct("<IIIIIIQ")
EMBEDDING_PAYLOAD_HEADER = struct.Struct("<IIIIIIIQQ")
EMBEDDING_RESPONSE_PAYLOAD_HEADER = struct.Struct("<IIIIIQ")
QKV_PROJECTION_PAYLOAD_HEADER = struct.Struct("<IIIIIIIIIIII")
QKV_PROJECTION_RESPONSE_PAYLOAD_HEADER = struct.Struct("<III")
ROPE_PAYLOAD_HEADER = struct.Struct("<IIIIIIII")
ROPE_RESPONSE_PAYLOAD_HEADER = struct.Struct("<II")
QK_SOFTMAX_PAYLOAD_HEADER = struct.Struct("<IIIIIIIII")
QK_SOFTMAX_RESPONSE_PAYLOAD_HEADER = struct.Struct("<II")
ATTENTION_OUT_PROJ_PAYLOAD_HEADER = struct.Struct("<IIII")
ADD_PAYLOAD_HEADER = struct.Struct("<IIII")
SWIGLU_MLP_PAYLOAD_HEADER = struct.Struct("<IIIIIIIII")
SWIGLU_MLP_RESPONSE_PAYLOAD_HEADER = struct.Struct("<II")
DEFAULT_PORT = 50052

KV_GQA_FLAG_RESET_SESSION = 1
KV_GQA_FLAG_DEBUG_REPEAT = 2
LM_HEAD_COMMAND_QUERY_STATUS = 0
LM_HEAD_COMMAND_LOAD_WEIGHT = 1
LM_HEAD_COMMAND_RUN_TOKEN = 2
LM_HEAD_FLAG_ENABLE_REPETITION_PENALTY = 1
LM_HEAD_FLAG_WANT_LOGITS = 2
LM_HEAD_FLAG_FIRST_CHUNK = 4
LM_HEAD_FLAG_LAST_CHUNK = 8
LM_HEAD_STATUS_OK = 0
LM_HEAD_STATUS_NOT_READY = 1
LM_HEAD_STATUS_ERROR = 2
EMBEDDING_COMMAND_QUERY_STATUS = 0
EMBEDDING_COMMAND_LOAD_WEIGHT = 1
EMBEDDING_COMMAND_RUN_TOKENS = 2
EMBEDDING_FLAG_FIRST_CHUNK = 4
EMBEDDING_FLAG_LAST_CHUNK = 8
EMBEDDING_STATUS_OK = 0
EMBEDDING_STATUS_NOT_READY = 1
EMBEDDING_STATUS_ERROR = 2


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


@dataclass(frozen=True)
class LmHeadResponse:
    status: int
    selected_token: int
    selected_score_bits: int
    logits_bytes: int
    hidden_size: int
    vocab_size: int
    weight_bytes: int
    logits_payload: bytes


@dataclass(frozen=True)
class EmbeddingResponse:
    status: int
    token_count: int
    hidden_size: int
    vocab_size: int
    output_bytes: int
    weight_bytes: int
    output_payload: bytes


@dataclass(frozen=True)
class QkvProjectionResponse:
    q_payload: bytes
    k_payload: bytes
    v_payload: bytes


@dataclass(frozen=True)
class RopeResponse:
    q_payload: bytes
    k_payload: bytes


@dataclass(frozen=True)
class QkSoftmaxResponse:
    context_payload: bytes
    weights_payload: bytes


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


def pack_kv_gqa_payload(
    layer_id: int,
    start_pos: int,
    token_count: int,
    flags: int,
    key_payload: bytes,
    value_payload: bytes,
) -> bytes:
    header = KV_GQA_PAYLOAD_HEADER.pack(
        layer_id,
        start_pos,
        token_count,
        len(key_payload),
        len(value_payload),
        flags,
    )
    return header + key_payload + value_payload


def unpack_kv_gqa_response_payload(payload: bytes) -> tuple[int, bytes]:
    if len(payload) < KV_GQA_RESPONSE_PAYLOAD_HEADER.size:
        raise RuntimeError("KV/GQA response payload too small")
    cache_len, debug_bytes = KV_GQA_RESPONSE_PAYLOAD_HEADER.unpack(
        payload[: KV_GQA_RESPONSE_PAYLOAD_HEADER.size]
    )
    debug_payload = payload[KV_GQA_RESPONSE_PAYLOAD_HEADER.size :]
    if len(debug_payload) != debug_bytes:
        raise RuntimeError(f"KV/GQA debug payload length mismatch: {len(debug_payload)} != {debug_bytes}")
    return int(cache_len), debug_payload


def _pack_lm_head_header(
    command: int,
    flags: int,
    hidden_size: int,
    vocab_size: int,
    repetition_penalty_bits: int,
    history_words: int,
    data0_bytes: int,
    data1_bytes: int,
    weight_total_bytes: int,
    weight_offset: int,
) -> bytes:
    return LM_HEAD_PAYLOAD_HEADER.pack(
        int(command),
        int(flags),
        int(hidden_size),
        int(vocab_size),
        int(repetition_penalty_bits),
        int(history_words),
        int(data0_bytes),
        int(data1_bytes),
        int(weight_total_bytes),
        int(weight_offset),
    )


def pack_lm_head_query_payload(hidden_size: int = 896, vocab_size: int = 151936) -> bytes:
    return _pack_lm_head_header(
        LM_HEAD_COMMAND_QUERY_STATUS,
        0,
        hidden_size,
        vocab_size,
        0,
        0,
        0,
        0,
        0,
        0,
    )


def pack_lm_head_load_weight_payload(
    flags: int,
    hidden_size: int,
    vocab_size: int,
    total_bytes: int,
    offset: int,
    weight_chunk: bytes,
) -> bytes:
    return _pack_lm_head_header(
        LM_HEAD_COMMAND_LOAD_WEIGHT,
        flags,
        hidden_size,
        vocab_size,
        0,
        0,
        len(weight_chunk),
        0,
        total_bytes,
        offset,
    ) + weight_chunk


def pack_lm_head_run_token_payload(
    flags: int,
    hidden_size: int,
    vocab_size: int,
    repetition_penalty_bits: int,
    hidden_payload: bytes,
    history_payload: bytes = b"",
) -> bytes:
    if len(history_payload) % 4 != 0:
        raise ValueError("LM_HEAD history payload length must be a multiple of 4 bytes")
    history_words = len(history_payload) // 4
    return _pack_lm_head_header(
        LM_HEAD_COMMAND_RUN_TOKEN,
        flags,
        hidden_size,
        vocab_size,
        repetition_penalty_bits,
        history_words,
        len(hidden_payload),
        len(history_payload),
        0,
        0,
    ) + hidden_payload + history_payload


def unpack_lm_head_response_payload(payload: bytes) -> LmHeadResponse:
    if len(payload) < LM_HEAD_RESPONSE_PAYLOAD_HEADER.size:
        raise RuntimeError("LM_HEAD response payload too small")
    (
        status,
        selected_token,
        selected_score_bits,
        logits_bytes,
        hidden_size,
        vocab_size,
        weight_bytes,
    ) = LM_HEAD_RESPONSE_PAYLOAD_HEADER.unpack(payload[: LM_HEAD_RESPONSE_PAYLOAD_HEADER.size])
    logits_payload = payload[LM_HEAD_RESPONSE_PAYLOAD_HEADER.size :]
    if len(logits_payload) != logits_bytes:
        raise RuntimeError(f"LM_HEAD logits payload length mismatch: {len(logits_payload)} != {logits_bytes}")
    return LmHeadResponse(
        status=int(status),
        selected_token=int(selected_token),
        selected_score_bits=int(selected_score_bits),
        logits_bytes=int(logits_bytes),
        hidden_size=int(hidden_size),
        vocab_size=int(vocab_size),
        weight_bytes=int(weight_bytes),
        logits_payload=logits_payload,
    )


def _pack_embedding_header(
    command: int,
    flags: int,
    hidden_size: int,
    vocab_size: int,
    token_count: int,
    data0_bytes: int,
    weight_total_bytes: int,
    weight_offset: int,
) -> bytes:
    return EMBEDDING_PAYLOAD_HEADER.pack(
        int(command),
        int(flags),
        int(hidden_size),
        int(vocab_size),
        int(token_count),
        int(data0_bytes),
        0,
        int(weight_total_bytes),
        int(weight_offset),
    )


def pack_embedding_query_payload(hidden_size: int = 896, vocab_size: int = 151936) -> bytes:
    return _pack_embedding_header(
        EMBEDDING_COMMAND_QUERY_STATUS,
        0,
        hidden_size,
        vocab_size,
        0,
        0,
        0,
        0,
    )


def pack_embedding_load_weight_payload(
    flags: int,
    hidden_size: int,
    vocab_size: int,
    total_bytes: int,
    offset: int,
    weight_chunk: bytes,
) -> bytes:
    return _pack_embedding_header(
        EMBEDDING_COMMAND_LOAD_WEIGHT,
        flags,
        hidden_size,
        vocab_size,
        0,
        len(weight_chunk),
        total_bytes,
        offset,
    ) + weight_chunk


def pack_embedding_run_tokens_payload(
    token_count: int,
    hidden_size: int,
    vocab_size: int,
    token_ids_payload: bytes,
) -> bytes:
    return _pack_embedding_header(
        EMBEDDING_COMMAND_RUN_TOKENS,
        0,
        hidden_size,
        vocab_size,
        token_count,
        len(token_ids_payload),
        0,
        0,
    ) + token_ids_payload


def unpack_embedding_response_payload(payload: bytes) -> EmbeddingResponse:
    if len(payload) < EMBEDDING_RESPONSE_PAYLOAD_HEADER.size:
        raise RuntimeError("EMBEDDING response payload too small")
    (
        status,
        token_count,
        hidden_size,
        vocab_size,
        output_bytes,
        weight_bytes,
    ) = EMBEDDING_RESPONSE_PAYLOAD_HEADER.unpack(payload[: EMBEDDING_RESPONSE_PAYLOAD_HEADER.size])
    output_payload = payload[EMBEDDING_RESPONSE_PAYLOAD_HEADER.size :]
    if len(output_payload) != output_bytes:
        raise RuntimeError(
            f"EMBEDDING output payload length mismatch: {len(output_payload)} != {output_bytes}"
        )
    return EmbeddingResponse(
        status=int(status),
        token_count=int(token_count),
        hidden_size=int(hidden_size),
        vocab_size=int(vocab_size),
        output_bytes=int(output_bytes),
        weight_bytes=int(weight_bytes),
        output_payload=output_payload,
    )


def pack_qkv_projection_payload(
    row_count: int,
    hidden_size: int,
    num_heads: int,
    num_kv_heads: int,
    head_dim: int,
    x_payload: bytes,
    wq_payload: bytes,
    wk_payload: bytes,
    wv_payload: bytes,
    bq_payload: bytes,
    bk_payload: bytes,
    bv_payload: bytes,
) -> bytes:
    header = QKV_PROJECTION_PAYLOAD_HEADER.pack(
        int(row_count),
        int(hidden_size),
        int(num_heads),
        int(num_kv_heads),
        int(head_dim),
        len(x_payload),
        len(wq_payload),
        len(wk_payload),
        len(wv_payload),
        len(bq_payload),
        len(bk_payload),
        len(bv_payload),
    )
    return header + x_payload + wq_payload + wk_payload + wv_payload + bq_payload + bk_payload + bv_payload


def unpack_qkv_projection_response_payload(payload: bytes) -> QkvProjectionResponse:
    if len(payload) < QKV_PROJECTION_RESPONSE_PAYLOAD_HEADER.size:
        raise RuntimeError("QKV response payload too small")
    q_bytes, k_bytes, v_bytes = QKV_PROJECTION_RESPONSE_PAYLOAD_HEADER.unpack(
        payload[: QKV_PROJECTION_RESPONSE_PAYLOAD_HEADER.size]
    )
    cursor = QKV_PROJECTION_RESPONSE_PAYLOAD_HEADER.size
    q_payload = payload[cursor : cursor + q_bytes]
    cursor += q_bytes
    k_payload = payload[cursor : cursor + k_bytes]
    cursor += k_bytes
    v_payload = payload[cursor : cursor + v_bytes]
    cursor += v_bytes
    if cursor != len(payload):
        raise RuntimeError(f"QKV response payload length mismatch: consumed {cursor}, got {len(payload)}")
    return QkvProjectionResponse(q_payload=q_payload, k_payload=k_payload, v_payload=v_payload)


def pack_rope_payload(
    token_count: int,
    num_heads: int,
    num_kv_heads: int,
    head_dim: int,
    q_payload: bytes,
    k_payload: bytes,
    cos_payload: bytes,
    sin_payload: bytes,
) -> bytes:
    header = ROPE_PAYLOAD_HEADER.pack(
        int(token_count),
        int(num_heads),
        int(num_kv_heads),
        int(head_dim),
        len(q_payload),
        len(k_payload),
        len(cos_payload),
        len(sin_payload),
    )
    return header + q_payload + k_payload + cos_payload + sin_payload


def unpack_rope_response_payload(payload: bytes) -> RopeResponse:
    if len(payload) < ROPE_RESPONSE_PAYLOAD_HEADER.size:
        raise RuntimeError("RoPE response payload too small")
    q_bytes, k_bytes = ROPE_RESPONSE_PAYLOAD_HEADER.unpack(
        payload[: ROPE_RESPONSE_PAYLOAD_HEADER.size]
    )
    cursor = ROPE_RESPONSE_PAYLOAD_HEADER.size
    q_payload = payload[cursor : cursor + q_bytes]
    cursor += q_bytes
    k_payload = payload[cursor : cursor + k_bytes]
    cursor += k_bytes
    if cursor != len(payload):
        raise RuntimeError(f"RoPE response payload length mismatch: consumed {cursor}, got {len(payload)}")
    return RopeResponse(q_payload=q_payload, k_payload=k_payload)


def pack_qk_softmax_payload(
    query_len: int,
    key_len: int,
    num_heads: int,
    num_kv_heads: int,
    head_dim: int,
    q_payload: bytes,
    k_payload: bytes,
    v_payload: bytes,
    flags: int = 0,
) -> bytes:
    header = QK_SOFTMAX_PAYLOAD_HEADER.pack(
        int(query_len),
        int(key_len),
        int(num_heads),
        int(num_kv_heads),
        int(head_dim),
        len(q_payload),
        len(k_payload),
        len(v_payload),
        int(flags),
    )
    return header + q_payload + k_payload + v_payload


def unpack_qk_softmax_response_payload(payload: bytes) -> QkSoftmaxResponse:
    if len(payload) < QK_SOFTMAX_RESPONSE_PAYLOAD_HEADER.size:
        raise RuntimeError("QK softmax response payload too small")
    context_bytes, weights_bytes = QK_SOFTMAX_RESPONSE_PAYLOAD_HEADER.unpack(
        payload[: QK_SOFTMAX_RESPONSE_PAYLOAD_HEADER.size]
    )
    cursor = QK_SOFTMAX_RESPONSE_PAYLOAD_HEADER.size
    context_payload = payload[cursor : cursor + context_bytes]
    cursor += context_bytes
    weights_payload = payload[cursor : cursor + weights_bytes]
    cursor += weights_bytes
    if cursor != len(payload):
        raise RuntimeError(f"QK softmax response payload length mismatch: consumed {cursor}, got {len(payload)}")
    return QkSoftmaxResponse(context_payload=context_payload, weights_payload=weights_payload)


def pack_attention_out_proj_payload(
    row_count: int,
    hidden_size: int,
    x_payload: bytes,
    weight_payload: bytes,
) -> bytes:
    header = ATTENTION_OUT_PROJ_PAYLOAD_HEADER.pack(
        int(row_count),
        int(hidden_size),
        len(x_payload),
        len(weight_payload),
    )
    return header + x_payload + weight_payload


def pack_add_payload(
    row_count: int,
    hidden_size: int,
    input0_payload: bytes,
    input1_payload: bytes,
) -> bytes:
    header = ADD_PAYLOAD_HEADER.pack(
        int(row_count),
        int(hidden_size),
        len(input0_payload),
        len(input1_payload),
    )
    return header + input0_payload + input1_payload


def pack_swiglu_mlp_payload(
    layer_id: int,
    row_count: int,
    hidden_size: int,
    intermediate_size: int,
    input_payload: bytes,
    gate_weight_payload: bytes = b"",
    up_weight_payload: bytes = b"",
    down_weight_payload: bytes = b"",
    flags: int = 0,
) -> bytes:
    header = SWIGLU_MLP_PAYLOAD_HEADER.pack(
        int(layer_id),
        int(row_count),
        int(hidden_size),
        int(intermediate_size),
        len(input_payload),
        len(gate_weight_payload),
        len(up_weight_payload),
        len(down_weight_payload),
        int(flags),
    )
    return (
        header
        + input_payload
        + gate_weight_payload
        + up_weight_payload
        + down_weight_payload
    )


def unpack_swiglu_mlp_response_payload(payload: bytes) -> tuple[int, bytes]:
    if len(payload) < SWIGLU_MLP_RESPONSE_PAYLOAD_HEADER.size:
        raise RuntimeError("SwiGLU MLP response payload too small")
    row_count, output_bytes = SWIGLU_MLP_RESPONSE_PAYLOAD_HEADER.unpack(
        payload[: SWIGLU_MLP_RESPONSE_PAYLOAD_HEADER.size]
    )
    output_payload = payload[SWIGLU_MLP_RESPONSE_PAYLOAD_HEADER.size :]
    if len(output_payload) != output_bytes:
        raise RuntimeError(
            "SwiGLU MLP output payload length mismatch: "
            f"{len(output_payload)} != {output_bytes}"
        )
    return int(row_count), output_payload
