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
QWEN_LAYER_TAIL_PAYLOAD_HEADER = struct.Struct("<IIIIIII")
QWEN_LAYER_TAIL_RESPONSE_PAYLOAD_HEADER = struct.Struct("<IIIII")
QWEN_LAYER_FULL_PAYLOAD_HEADER = struct.Struct("<IIIIIIIIIIIIII")
QWEN_LAYER_FULL_RESPONSE_PAYLOAD_HEADER = struct.Struct("<IIIIIIII")
RUN_GENERATE_PAYLOAD_HEADER = struct.Struct("<IIIII")
RUN_GENERATE_RESPONSE_PAYLOAD_HEADER = struct.Struct("<IIIIIIII")
RUN_GENERATE_MAGIC = 0x314E4547
RUN_GENERATE_FLAG_RESET_SESSION = 0x00000001
RUN_GENERATE_FLAG_DEBUG_TRACE = 0x00000002
RUN_GENERATE_FLAG_DISABLE_PL_KV_DIRECT = 0x00000004
RUN_GENERATE_TRACE_MAGIC = 0x31435254
RUN_GENERATE_TRACE_VERSION = 2
RUN_GENERATE_TRACE_MODULE_COUNT = 32
RUN_GENERATE_TRACE_V1_HEADER = struct.Struct("<" + "I" * 24)
RUN_GENERATE_TRACE_V2_HEADER = struct.Struct("<" + "I" * (24 + 2 * RUN_GENERATE_TRACE_MODULE_COUNT))
DEFAULT_PORT = 50052

RUN_GENERATE_TRACE_MODULE_NAMES = (
    "embedding",
    "input_rms_weight_load",
    "input_rms",
    "qkv_weight_load",
    "qkv_projection",
    "rope_table_load",
    "rope",
    "kv_shadow_store",
    "kv_transpose_update",
    "kv_cache_update",
    "q_transpose",
    "kv_shadow_compact_load",
    "qk_softmax_attention",
    "attn_out_weight_load",
    "attn_out_proj",
    "attn_residual_add",
    "post_rms_weight_load",
    "post_rms",
    "swiglu_bf16_to_fp16",
    "swiglu_weight_load",
    "swiglu_mlp",
    "swiglu_fp32_to_bf16",
    "mlp_residual_add",
    "final_rms_weight_load",
    "final_rms",
    "final_bf16_to_fp16",
    "lm_head",
)

FPGA_REQ_FLAG_USE_SD_WEIGHTS = 0x00000001
FPGA_REQ_FLAG_LAYER_SHIFT = 8
FPGA_REQ_FLAG_LAYER_MASK = 0x0000FF00
FPGA_REQ_FLAG_WEIGHT_KIND_SHIFT = 16
FPGA_REQ_FLAG_WEIGHT_KIND_MASK = 0x00FF0000
FPGA_SD_WEIGHT_KIND_NONE = 0
FPGA_SD_WEIGHT_KIND_RMS_INPUT = 1
FPGA_SD_WEIGHT_KIND_RMS_POST = 2
FPGA_SD_WEIGHT_KIND_RMS_FINAL = 3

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
QWEN_LAYER_FULL_MAGIC = 0x314C5751
QWEN_LAYER_FULL_FLAG_LOAD_HIDDEN = 0x00000001
QWEN_LAYER_FULL_FLAG_RETURN_HIDDEN = 0x00000002
QWEN_LAYER_FULL_FLAG_RESET_KV = 0x00000004
QWEN_LAYER_FULL_FLAG_CAUSAL = 0x00000008
QWEN_LAYER_FULL_STAGE_INPUT_RMS = 0x00000001
QWEN_LAYER_FULL_STAGE_QKV = 0x00000002
QWEN_LAYER_FULL_STAGE_ROPE = 0x00000004
QWEN_LAYER_FULL_STAGE_KV_CACHE = 0x00000008
QWEN_LAYER_FULL_STAGE_QK = 0x00000010
QWEN_LAYER_FULL_STAGE_ATTN_OUT = 0x00000020
QWEN_LAYER_FULL_STAGE_ATTN_ADD = 0x00000040
QWEN_LAYER_FULL_STAGE_POST_RMS = 0x00000080
QWEN_LAYER_FULL_STAGE_SWIGLU = 0x00000100
QWEN_LAYER_FULL_STAGE_MLP_ADD = 0x00000200
QWEN_LAYER_FULL_STAGE_ALL = 0x000003FF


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
    RUN_QWEN_FULL_LAYER = 103
    RUN_GENERATE = 104
    SD_WEIGHT_STATUS = 200
    SD_WEIGHT_LOAD_SHARED = 201
    SD_WEIGHT_CLEAR_CACHE = 202
    SD_WEIGHT_PRELOAD_ALL = 203
    SD_WEIGHT_PRELOAD_LAYER = 204
    SD_WEIGHT_PRELOAD_FINAL = 205
    SD_WEIGHT_PRELOAD_ROPE = 206
    SD_WEIGHT_PROBE_SHARED = 207
    SD_WEIGHT_READ_SHARED_CHUNK = 208
    SD_WEIGHT_LOAD_SHARED_CHUNK = 209


class FpgaStatus(enum.IntEnum):
    OK = 0
    ERROR = 1
    BAD_REQUEST = 2
    UNSUPPORTED = 3
    TIMEOUT = 4
    IP_NOT_READY = 5
    BUSY = 6
    MODEL_NOT_READY = 7
    SEQUENCE_LIMIT = 8
    STATE_MISMATCH = 9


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


@dataclass(frozen=True)
class QwenLayerTailResponse:
    layer_id: int
    row_count: int
    hidden_size: int
    output_bytes: int
    stage_mask: int
    output_payload: bytes


@dataclass(frozen=True)
class QwenLayerFullResponse:
    layer_id: int
    row_count: int
    hidden_size: int
    cache_len: int
    output_bytes: int
    stage_mask: int
    active_slot: int
    output_payload: bytes


@dataclass(frozen=True)
class GenerateResponse:
    state: int
    prompt_len: int
    generated_len: int
    cache_len: int
    error_layer: int
    error_state: int
    output_bytes: int
    generated_tokens: tuple[int, ...]
    debug_trace: "GenerateDebugTrace | None" = None


@dataclass(frozen=True)
class GenerateDebugTrace:
    step_count: int
    last_state: int
    last_layer: int
    last_token: int
    last_selected_token: int
    state_count: tuple[int, ...]
    state_time_us: tuple[int, ...]
    module_count: tuple[int, ...] = ()
    module_time_us: tuple[int, ...] = ()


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


def make_sd_weight_flags(layer_id: int = 0, weight_kind: int = FPGA_SD_WEIGHT_KIND_NONE) -> int:
    if not 0 <= int(layer_id) <= 255:
        raise ValueError("layer_id must fit in 8 bits")
    if not 0 <= int(weight_kind) <= 255:
        raise ValueError("weight_kind must fit in 8 bits")
    return (
        FPGA_REQ_FLAG_USE_SD_WEIGHTS
        | ((int(layer_id) << FPGA_REQ_FLAG_LAYER_SHIFT) & FPGA_REQ_FLAG_LAYER_MASK)
        | ((int(weight_kind) << FPGA_REQ_FLAG_WEIGHT_KIND_SHIFT) & FPGA_REQ_FLAG_WEIGHT_KIND_MASK)
    )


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


def pack_run_generate_payload(
    prompt_ids: list[int] | tuple[int, ...],
    max_new_tokens: int,
    stop_token_id: int = 0xFFFFFFFF,
    flags: int = RUN_GENERATE_FLAG_RESET_SESSION,
) -> bytes:
    tokens = tuple(int(token_id) for token_id in prompt_ids)
    if not tokens or len(tokens) > 36:
        raise ValueError("RUN_GENERATE prompt must contain 1..36 tokens")
    header = RUN_GENERATE_PAYLOAD_HEADER.pack(
        RUN_GENERATE_MAGIC,
        len(tokens),
        int(max_new_tokens),
        int(stop_token_id),
        int(flags),
    )
    return header + struct.pack(f"<{len(tokens)}I", *tokens)


def unpack_run_generate_response_payload(payload: bytes) -> GenerateResponse:
    header_size = RUN_GENERATE_RESPONSE_PAYLOAD_HEADER.size
    if len(payload) < header_size:
        raise RuntimeError("RUN_GENERATE response payload too small")
    (
        magic,
        state,
        prompt_len,
        generated_len,
        cache_len,
        error_layer,
        error_state,
        output_bytes,
    ) = RUN_GENERATE_RESPONSE_PAYLOAD_HEADER.unpack(payload[:header_size])
    if magic != RUN_GENERATE_MAGIC:
        raise RuntimeError(f"bad RUN_GENERATE response magic: 0x{magic:08x}")
    token_start = header_size
    token_end = token_start + output_bytes
    if len(payload) < token_end or output_bytes != generated_len * 4:
        raise RuntimeError(
            "RUN_GENERATE token payload length mismatch: "
            f"payload={len(payload)} output_bytes={output_bytes} generated_len={generated_len}"
        )
    token_payload = payload[token_start:token_end]
    tokens = tuple(struct.unpack(f"<{generated_len}I", token_payload)) if generated_len else ()
    debug_trace = None
    trailer = payload[token_end:]
    if trailer:
        if len(trailer) == RUN_GENERATE_TRACE_V1_HEADER.size:
            values = RUN_GENERATE_TRACE_V1_HEADER.unpack(trailer)
        elif len(trailer) == RUN_GENERATE_TRACE_V2_HEADER.size:
            values = RUN_GENERATE_TRACE_V2_HEADER.unpack(trailer)
        else:
            raise RuntimeError(f"RUN_GENERATE debug trace length mismatch: {len(trailer)}")
        if values[0] != RUN_GENERATE_TRACE_MAGIC:
            raise RuntimeError("bad RUN_GENERATE debug trace header")
        if values[1] not in (1, RUN_GENERATE_TRACE_VERSION):
            raise RuntimeError(f"unsupported RUN_GENERATE debug trace version: {values[1]}")
        if values[2] != len(trailer):
            raise RuntimeError(f"RUN_GENERATE debug trace bytes mismatch: {values[2]} != {len(trailer)}")
        module_count = ()
        module_time_us = ()
        if values[1] >= 2:
            module_count_start = 24
            module_time_start = module_count_start + RUN_GENERATE_TRACE_MODULE_COUNT
            module_time_end = module_time_start + RUN_GENERATE_TRACE_MODULE_COUNT
            module_count = tuple(int(value) for value in values[module_count_start:module_time_start])
            module_time_us = tuple(int(value) for value in values[module_time_start:module_time_end])
        debug_trace = GenerateDebugTrace(
            step_count=int(values[3]),
            last_state=int(values[4]),
            last_layer=int(values[5]),
            last_token=int(values[6]),
            last_selected_token=int(values[7]),
            state_count=tuple(int(value) for value in values[8:16]),
            state_time_us=tuple(int(value) for value in values[16:24]),
            module_count=module_count,
            module_time_us=module_time_us,
        )
    return GenerateResponse(
        state=int(state),
        prompt_len=int(prompt_len),
        generated_len=int(generated_len),
        cache_len=int(cache_len),
        error_layer=int(error_layer),
        error_state=int(error_state),
        output_bytes=int(output_bytes),
        generated_tokens=tokens,
        debug_trace=debug_trace,
    )


def pack_qwen_layer_tail_payload(
    layer_id: int,
    row_count: int,
    hidden_size: int,
    eps_bits: int,
    residual_payload: bytes,
    context_payload: bytes,
    flags: int = 0,
) -> bytes:
    header = QWEN_LAYER_TAIL_PAYLOAD_HEADER.pack(
        int(layer_id),
        int(row_count),
        int(hidden_size),
        int(eps_bits),
        len(residual_payload),
        len(context_payload),
        int(flags),
    )
    return header + residual_payload + context_payload


def unpack_qwen_layer_tail_response_payload(payload: bytes) -> QwenLayerTailResponse:
    if len(payload) < QWEN_LAYER_TAIL_RESPONSE_PAYLOAD_HEADER.size:
        raise RuntimeError("Qwen layer-tail response payload too small")
    layer_id, row_count, hidden_size, output_bytes, stage_mask = QWEN_LAYER_TAIL_RESPONSE_PAYLOAD_HEADER.unpack(
        payload[: QWEN_LAYER_TAIL_RESPONSE_PAYLOAD_HEADER.size]
    )
    output_payload = payload[QWEN_LAYER_TAIL_RESPONSE_PAYLOAD_HEADER.size :]
    if len(output_payload) != output_bytes:
        raise RuntimeError(
            "Qwen layer-tail output payload length mismatch: "
            f"{len(output_payload)} != {output_bytes}"
        )
    return QwenLayerTailResponse(
        layer_id=int(layer_id),
        row_count=int(row_count),
        hidden_size=int(hidden_size),
        output_bytes=int(output_bytes),
        stage_mask=int(stage_mask),
        output_payload=output_payload,
    )


def pack_qwen_layer_full_payload(
    layer_id: int,
    row_count: int,
    hidden_size: int,
    num_heads: int,
    num_kv_heads: int,
    head_dim: int,
    cache_start: int,
    cache_len: int,
    eps_bits: int,
    flags: int,
    hidden_payload: bytes,
    cos_payload: bytes,
    sin_payload: bytes,
) -> bytes:
    header = QWEN_LAYER_FULL_PAYLOAD_HEADER.pack(
        QWEN_LAYER_FULL_MAGIC,
        int(layer_id),
        int(row_count),
        int(hidden_size),
        int(num_heads),
        int(num_kv_heads),
        int(head_dim),
        int(cache_start),
        int(cache_len),
        int(eps_bits),
        int(flags),
        len(hidden_payload),
        len(cos_payload),
        len(sin_payload),
    )
    return header + hidden_payload + cos_payload + sin_payload


def unpack_qwen_layer_full_response_payload(payload: bytes) -> QwenLayerFullResponse:
    if len(payload) < QWEN_LAYER_FULL_RESPONSE_PAYLOAD_HEADER.size:
        raise RuntimeError("Qwen full-layer response payload too small")
    (
        magic,
        layer_id,
        row_count,
        hidden_size,
        cache_len,
        output_bytes,
        stage_mask,
        active_slot,
    ) = QWEN_LAYER_FULL_RESPONSE_PAYLOAD_HEADER.unpack(
        payload[: QWEN_LAYER_FULL_RESPONSE_PAYLOAD_HEADER.size]
    )
    if magic != QWEN_LAYER_FULL_MAGIC:
        raise RuntimeError(f"bad Qwen full-layer response magic: 0x{magic:08x}")
    output_payload = payload[QWEN_LAYER_FULL_RESPONSE_PAYLOAD_HEADER.size :]
    if len(output_payload) != output_bytes:
        raise RuntimeError(
            "Qwen full-layer output payload length mismatch: "
            f"{len(output_payload)} != {output_bytes}"
        )
    return QwenLayerFullResponse(
        layer_id=int(layer_id),
        row_count=int(row_count),
        hidden_size=int(hidden_size),
        cache_len=int(cache_len),
        output_bytes=int(output_bytes),
        stage_mask=int(stage_mask),
        active_slot=int(active_slot),
        output_payload=output_payload,
    )
