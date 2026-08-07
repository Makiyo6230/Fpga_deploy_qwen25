#include "fpga_runtime.h"

#include <string.h>

#include "op_add.h"
#include "op_attention_out_proj.h"
#include "op_embedding.h"
#include "op_kv_cache.h"
#include "op_lm_head.h"
#include "op_qk_softmax.h"
#include "op_qkv_projection.h"
#include "op_rope.h"
#include "op_rmsnorm.h"
#include "op_swiglu_mlp.h"

#ifdef XILINX_STANDALONE
#include "xil_printf.h"
#include "xtime_l.h"
#endif

#define KV_GQA_KV_HEADS 2U
#define KV_GQA_Q_HEADS 14U
#define KV_GQA_HEAD_DIM 64U
#define KV_GQA_MAX_UPDATE_TOKENS 64U
#define KV_GQA_MAX_SEQ 2048U
#define KV_GQA_FLAG_RESET_SESSION 1U
#define KV_GQA_FLAG_DEBUG_REPEAT 2U
#define LM_HEAD_COMMAND_QUERY_STATUS 0U
#define LM_HEAD_COMMAND_LOAD_WEIGHT 1U
#define LM_HEAD_COMMAND_RUN_TOKEN 2U
#define EMBEDDING_COMMAND_QUERY_STATUS 0U
#define EMBEDDING_COMMAND_LOAD_WEIGHT 1U
#define EMBEDDING_COMMAND_RUN_TOKENS 2U
#define SWIGLU_MLP_LAYERS 24U
#define SWIGLU_MLP_FIXED_ROWS 36U
#define SWIGLU_MLP_HIDDEN_SIZE 896U
#define SWIGLU_MLP_INTERMEDIATE_SIZE 4864U
#define SWIGLU_MLP_FP16_BYTES 2U
#define SWIGLU_MLP_FP32_BYTES 4U
#define SWIGLU_MLP_GATE_WEIGHT_BYTES \
    (SWIGLU_MLP_INTERMEDIATE_SIZE * SWIGLU_MLP_HIDDEN_SIZE * SWIGLU_MLP_FP16_BYTES)
#define SWIGLU_MLP_UP_WEIGHT_BYTES SWIGLU_MLP_GATE_WEIGHT_BYTES
#define SWIGLU_MLP_DOWN_WEIGHT_BYTES \
    (SWIGLU_MLP_HIDDEN_SIZE * SWIGLU_MLP_INTERMEDIATE_SIZE * SWIGLU_MLP_FP16_BYTES)
#define SWIGLU_MLP_ALL_WEIGHT_BYTES \
    (SWIGLU_MLP_GATE_WEIGHT_BYTES + SWIGLU_MLP_UP_WEIGHT_BYTES + SWIGLU_MLP_DOWN_WEIGHT_BYTES)
#define SWIGLU_MLP_FIXED_INPUT_BYTES \
    (SWIGLU_MLP_FIXED_ROWS * SWIGLU_MLP_HIDDEN_SIZE * SWIGLU_MLP_FP16_BYTES)
#define SWIGLU_MLP_FIXED_OUTPUT_BYTES \
    (SWIGLU_MLP_FIXED_ROWS * SWIGLU_MLP_HIDDEN_SIZE * SWIGLU_MLP_FP32_BYTES)
#define ROPE_MAX_TOKEN_COUNT 36U
#define ROPE_NUM_HEADS 14U
#define ROPE_NUM_KV_HEADS 2U
#define ROPE_HEAD_DIM 64U
#define ROPE_BF16_BYTES 2U
#define QK_MAX_QUERY_LEN 36U
#define QK_MAX_CACHE_LEN 64U
#define QK_NUM_HEADS 14U
#define QK_NUM_KV_HEADS 2U
#define QK_HEAD_DIM 64U
#define QK_BF16_BYTES 2U
#define QK_FLAG_CAUSAL 0x1U

typedef struct __attribute__((packed)) {
    uint32_t row_count;
    uint32_t hidden_size;
    uint32_t eps_bits;
    uint32_t input_bytes;
    uint32_t weight_bytes;
} rmsnorm_request_payload_t;

typedef struct __attribute__((packed)) {
    uint32_t layer_id;
    uint32_t start_pos;
    uint32_t token_count;
    uint32_t k_bytes;
    uint32_t v_bytes;
    uint32_t flags;
} kv_gqa_request_payload_t;

typedef struct __attribute__((packed)) {
    uint32_t cache_len;
    uint32_t debug_bytes;
} kv_gqa_response_payload_t;

typedef struct __attribute__((packed)) {
    uint32_t command;
    uint32_t flags;
    uint32_t hidden_size;
    uint32_t vocab_size;
    uint32_t repetition_penalty_bits;
    uint32_t history_words;
    uint32_t data0_bytes;
    uint32_t data1_bytes;
    uint64_t weight_total_bytes;
    uint64_t weight_offset;
} lm_head_request_payload_t;

typedef struct __attribute__((packed)) {
    uint32_t status;
    uint32_t selected_token;
    uint32_t selected_score_bits;
    uint32_t logits_bytes;
    uint32_t hidden_size;
    uint32_t vocab_size;
    uint64_t weight_bytes;
} lm_head_response_payload_t;

typedef struct __attribute__((packed)) {
    uint32_t command;
    uint32_t flags;
    uint32_t hidden_size;
    uint32_t vocab_size;
    uint32_t token_count;
    uint32_t data0_bytes;
    uint32_t reserved0;
    uint64_t weight_total_bytes;
    uint64_t weight_offset;
} embedding_request_payload_t;

typedef struct __attribute__((packed)) {
    uint32_t status;
    uint32_t token_count;
    uint32_t hidden_size;
    uint32_t vocab_size;
    uint32_t output_bytes;
    uint64_t weight_bytes;
} embedding_response_payload_t;

typedef struct __attribute__((packed)) {
    uint32_t row_count;
    uint32_t hidden_size;
    uint32_t num_heads;
    uint32_t num_kv_heads;
    uint32_t head_dim;
    uint32_t x_bytes;
    uint32_t wq_bytes;
    uint32_t wk_bytes;
    uint32_t wv_bytes;
    uint32_t bq_bytes;
    uint32_t bk_bytes;
    uint32_t bv_bytes;
} qkv_projection_request_payload_t;

typedef struct __attribute__((packed)) {
    uint32_t q_bytes;
    uint32_t k_bytes;
    uint32_t v_bytes;
} qkv_projection_response_payload_t;

typedef struct __attribute__((packed)) {
    uint32_t token_count;
    uint32_t num_heads;
    uint32_t num_kv_heads;
    uint32_t head_dim;
    uint32_t q_bytes;
    uint32_t k_bytes;
    uint32_t cos_bytes;
    uint32_t sin_bytes;
} rope_request_payload_t;

typedef struct __attribute__((packed)) {
    uint32_t q_bytes;
    uint32_t k_bytes;
} rope_response_payload_t;

typedef struct __attribute__((packed)) {
    uint32_t query_len;
    uint32_t key_len;
    uint32_t num_heads;
    uint32_t num_kv_heads;
    uint32_t head_dim;
    uint32_t q_bytes;
    uint32_t k_bytes;
    uint32_t v_bytes;
    uint32_t flags;
} qk_softmax_request_payload_t;

typedef struct __attribute__((packed)) {
    uint32_t context_bytes;
    uint32_t weights_bytes;
} qk_softmax_response_payload_t;

typedef struct __attribute__((packed)) {
    uint32_t row_count;
    uint32_t hidden_size;
    uint32_t x_bytes;
    uint32_t weight_bytes;
} attention_out_proj_request_payload_t;

typedef struct __attribute__((packed)) {
    uint32_t row_count;
    uint32_t hidden_size;
    uint32_t input0_bytes;
    uint32_t input1_bytes;
} add_request_payload_t;

typedef struct __attribute__((packed)) {
    uint32_t layer_id;
    uint32_t row_count;
    uint32_t hidden_size;
    uint32_t intermediate_size;
    uint32_t input_bytes;
    uint32_t gate_weight_bytes;
    uint32_t up_weight_bytes;
    uint32_t down_weight_bytes;
    uint32_t flags;
} swiglu_mlp_request_payload_t;

typedef struct __attribute__((packed)) {
    uint32_t row_count;
    uint32_t output_bytes;
} swiglu_mlp_response_payload_t;

static uint32_t g_swiglu_mlp_weights_valid;
static uint32_t g_swiglu_mlp_cached_layer;

#ifdef XILINX_STANDALONE
typedef XTime fpga_runtime_tick_t;

static void runtime_time_get(fpga_runtime_tick_t *tick)
{
    XTime_GetTime(tick);
}

static uint32_t runtime_ticks_to_us32(fpga_runtime_tick_t ticks)
{
    const uint64_t us = ((uint64_t)ticks * 1000000ULL) / (uint64_t)COUNTS_PER_SECOND;
    return us > 0xFFFFFFFFULL ? 0xFFFFFFFFU : (uint32_t)us;
}
#else
typedef uint64_t fpga_runtime_tick_t;

static void runtime_time_get(fpga_runtime_tick_t *tick)
{
    if (tick != 0) {
        *tick = 0ULL;
    }
}

static uint32_t runtime_ticks_to_us32(fpga_runtime_tick_t ticks)
{
    (void)ticks;
    return 0U;
}
#endif

static void runtime_hw_timer_start(fpga_runtime_tick_t *start)
{
    runtime_time_get(start);
}

static void runtime_hw_timer_stop(fpga_runtime_tick_t start, uint32_t *hw_time_us)
{
    fpga_runtime_tick_t end;
    if (hw_time_us == 0) {
        return;
    }
    runtime_time_get(&end);
    *hw_time_us = runtime_ticks_to_us32(end - start);
}

fpga_status_t fpga_runtime_init(fpga_runtime_t *runtime)
{
    if (runtime == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    g_swiglu_mlp_weights_valid = 0U;
    g_swiglu_mlp_cached_layer = 0U;
    return fpga_buffers_init(&runtime->buffers);
}

static fpga_status_t dispatch_rmsnorm(
    fpga_runtime_t *runtime,
    const uint8_t *payload,
    uint32_t payload_bytes,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes,
    uint32_t *hw_time_us)
{
    rmsnorm_request_payload_t request;
    const uint8_t *input_payload;
    const uint8_t *weight_payload;
    fpga_buffer_t input_buffer;
    fpga_buffer_t weight_buffer;
    fpga_buffer_t output_buffer;
    rmsnorm_params_t params;
    fpga_status_t status;
    fpga_runtime_tick_t hw_start;
    uint32_t expected_input_bytes;
    uint32_t expected_payload_bytes;

    if (payload == 0 || payload_bytes < sizeof(request)) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    memcpy(&request, payload, sizeof(request));
    if (request.hidden_size != FPGA_HIDDEN_SIZE || request.row_count == 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    expected_input_bytes = request.row_count * request.hidden_size * FPGA_BF16_BYTES;
    if (request.input_bytes != expected_input_bytes ||
        request.weight_bytes != FPGA_WEIGHT_RMS_BYTES) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    expected_payload_bytes = sizeof(request) + request.input_bytes + request.weight_bytes;
    if (request.input_bytes > runtime->buffers.activation_a.bytes ||
        request.input_bytes > runtime->buffers.output.bytes ||
        request.weight_bytes > runtime->buffers.weights.bytes ||
        request.input_bytes > response_payload_capacity ||
        payload_bytes != expected_payload_bytes) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    input_payload = payload + sizeof(request);
    weight_payload = input_payload + request.input_bytes;
    memcpy(runtime->buffers.activation_a.addr, input_payload, request.input_bytes);
    memcpy(runtime->buffers.weights.addr, weight_payload, request.weight_bytes);

    input_buffer.addr = runtime->buffers.activation_a.addr;
    input_buffer.bytes = request.input_bytes;
    weight_buffer.addr = runtime->buffers.weights.addr;
    weight_buffer.bytes = request.weight_bytes;
    output_buffer.addr = runtime->buffers.output.addr;
    output_buffer.bytes = request.input_bytes;

    params.row_count = request.row_count;
    params.hidden_size = request.hidden_size;
    params.eps_bits = request.eps_bits;

    runtime_hw_timer_start(&hw_start);
    status = op_rmsnorm_run(
        &input_buffer,
        &weight_buffer,
        &output_buffer,
        &params);
    runtime_hw_timer_stop(hw_start, hw_time_us);
    if (status != FPGA_STATUS_OK) {
        return status;
    }

    memcpy(response_payload, runtime->buffers.output.addr, request.input_bytes);
    *response_payload_bytes = request.input_bytes;
    return FPGA_STATUS_OK;
}

static fpga_status_t dispatch_kv_gqa(
    fpga_runtime_t *runtime,
    const uint8_t *payload,
    uint32_t payload_bytes,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes,
    uint32_t *hw_time_us)
{
    kv_gqa_request_payload_t request;
    kv_gqa_response_payload_t response;
    fpga_buffer_t k_input_buffer;
    fpga_buffer_t v_input_buffer;
    fpga_buffer_t k_debug_buffer;
    fpga_buffer_t v_debug_buffer;
    kv_cache_params_t params;
    fpga_status_t status;
    fpga_runtime_tick_t hw_start;
    const uint8_t *k_payload;
    const uint8_t *v_payload;
    uint32_t expected_bytes;
    uint32_t expected_payload_bytes;
    uint32_t debug_each_bytes = 0U;
    uint32_t debug_total_bytes = 0U;

    if (payload == 0 || payload_bytes < sizeof(request)) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    memcpy(&request, payload, sizeof(request));
    if (request.layer_id >= 24U ||
        request.token_count == 0U ||
        request.token_count > KV_GQA_MAX_UPDATE_TOKENS ||
        request.start_pos + request.token_count > KV_GQA_MAX_SEQ) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if ((request.flags & KV_GQA_FLAG_RESET_SESSION) != 0U && request.start_pos != 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if ((request.flags & KV_GQA_FLAG_DEBUG_REPEAT) != 0U &&
        request.start_pos + request.token_count > KV_GQA_MAX_UPDATE_TOKENS) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    expected_bytes = KV_GQA_KV_HEADS * request.token_count * KV_GQA_HEAD_DIM * FPGA_BF16_BYTES;
    expected_payload_bytes = sizeof(request) + request.k_bytes + request.v_bytes;
    if (request.k_bytes != expected_bytes ||
        request.v_bytes != expected_bytes ||
        payload_bytes != expected_payload_bytes) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (request.k_bytes > runtime->buffers.activation_a.bytes ||
        request.v_bytes > runtime->buffers.activation_b.bytes) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (sizeof(response) > response_payload_capacity) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    if ((request.flags & KV_GQA_FLAG_DEBUG_REPEAT) != 0U) {
        debug_each_bytes = KV_GQA_Q_HEADS * (request.start_pos + request.token_count) * KV_GQA_HEAD_DIM * FPGA_BF16_BYTES;
        debug_total_bytes = 2U * debug_each_bytes;
        if (debug_each_bytes > runtime->buffers.output.bytes ||
            debug_each_bytes > runtime->buffers.workspace.bytes ||
            sizeof(response) + debug_total_bytes > response_payload_capacity) {
            return FPGA_STATUS_BAD_REQUEST;
        }
    }

    k_payload = payload + sizeof(request);
    v_payload = k_payload + request.k_bytes;
    memcpy(runtime->buffers.activation_a.addr, k_payload, request.k_bytes);
    memcpy(runtime->buffers.activation_b.addr, v_payload, request.v_bytes);

    k_input_buffer.addr = runtime->buffers.activation_a.addr;
    k_input_buffer.bytes = request.k_bytes;
    v_input_buffer.addr = runtime->buffers.activation_b.addr;
    v_input_buffer.bytes = request.v_bytes;
    k_debug_buffer.addr = runtime->buffers.output.addr;
    k_debug_buffer.bytes = runtime->buffers.output.bytes;
    v_debug_buffer.addr = runtime->buffers.workspace.addr;
    v_debug_buffer.bytes = runtime->buffers.workspace.bytes;

    params.layer_id = request.layer_id;
    params.start_pos = request.start_pos;
    params.token_count = request.token_count;
    params.flags = request.flags;
    params.cache_len = 0U;

    runtime_hw_timer_start(&hw_start);
    status = op_kv_cache_update_run(
        &k_input_buffer,
        &v_input_buffer,
        &k_debug_buffer,
        &v_debug_buffer,
        &params);
    runtime_hw_timer_stop(hw_start, hw_time_us);
    if (status != FPGA_STATUS_OK) {
        return status;
    }

    response.cache_len = params.cache_len;
    response.debug_bytes = debug_total_bytes;
    memcpy(response_payload, &response, sizeof(response));
    *response_payload_bytes = sizeof(response);
    if (debug_total_bytes != 0U) {
        memcpy(response_payload + *response_payload_bytes, runtime->buffers.output.addr, debug_each_bytes);
        *response_payload_bytes += debug_each_bytes;
        memcpy(response_payload + *response_payload_bytes, runtime->buffers.workspace.addr, debug_each_bytes);
        *response_payload_bytes += debug_each_bytes;
    }
    return FPGA_STATUS_OK;
}

static fpga_status_t dispatch_qkv_projection(
    fpga_runtime_t *runtime,
    const uint8_t *payload,
    uint32_t payload_bytes,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes,
    uint32_t *hw_time_us)
{
    qkv_projection_request_payload_t request;
    qkv_projection_response_payload_t response;
    qkv_projection_params_t params;
    fpga_buffer_t x_buffer;
    fpga_buffer_t wq_buffer;
    fpga_buffer_t wk_buffer;
    fpga_buffer_t wv_buffer;
    fpga_buffer_t bq_buffer;
    fpga_buffer_t bk_buffer;
    fpga_buffer_t bv_buffer;
    fpga_buffer_t q_buffer;
    fpga_buffer_t k_buffer;
    fpga_buffer_t v_buffer;
    const uint8_t *cursor;
    uint8_t *weight_cursor;
    uint32_t q_bytes;
    uint32_t k_bytes;
    uint32_t v_bytes;
    uint32_t expected_x_bytes;
    uint32_t expected_wq_bytes;
    uint32_t expected_wkv_bytes;
    uint32_t expected_bq_bytes;
    uint32_t expected_bkv_bytes;
    uint32_t total_weight_bytes;
    uint32_t expected_payload_bytes;
    fpga_status_t status;
    fpga_runtime_tick_t hw_start;

    if (payload == 0 || payload_bytes < sizeof(request)) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    memcpy(&request, payload, sizeof(request));
    if (request.row_count == 0U ||
        request.hidden_size != FPGA_HIDDEN_SIZE ||
        request.num_heads != 14U ||
        request.num_kv_heads != 2U ||
        request.head_dim != 64U) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    expected_x_bytes = request.row_count * request.hidden_size * FPGA_BF16_BYTES;
    expected_wq_bytes = request.hidden_size * request.hidden_size * FPGA_BF16_BYTES;
    expected_wkv_bytes = request.num_kv_heads * request.head_dim * request.hidden_size * FPGA_BF16_BYTES;
    expected_bq_bytes = request.hidden_size * FPGA_BF16_BYTES;
    expected_bkv_bytes = request.num_kv_heads * request.head_dim * FPGA_BF16_BYTES;
    q_bytes = expected_x_bytes;
    k_bytes = request.row_count * request.num_kv_heads * request.head_dim * FPGA_BF16_BYTES;
    v_bytes = k_bytes;
    total_weight_bytes = request.wq_bytes + request.wk_bytes + request.wv_bytes +
                         request.bq_bytes + request.bk_bytes + request.bv_bytes;
    expected_payload_bytes = sizeof(request) + request.x_bytes + total_weight_bytes;

    if (request.x_bytes != expected_x_bytes ||
        request.wq_bytes != expected_wq_bytes ||
        request.wk_bytes != expected_wkv_bytes ||
        request.wv_bytes != expected_wkv_bytes ||
        request.bq_bytes != expected_bq_bytes ||
        request.bk_bytes != expected_bkv_bytes ||
        request.bv_bytes != expected_bkv_bytes ||
        payload_bytes != expected_payload_bytes ||
        request.x_bytes > runtime->buffers.activation_a.bytes ||
        total_weight_bytes > runtime->buffers.weights.bytes ||
        q_bytes > runtime->buffers.output.bytes ||
        k_bytes + v_bytes > runtime->buffers.workspace.bytes ||
        sizeof(response) + q_bytes + k_bytes + v_bytes > response_payload_capacity) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    cursor = payload + sizeof(request);
    memcpy(runtime->buffers.activation_a.addr, cursor, request.x_bytes);
    cursor += request.x_bytes;

    weight_cursor = (uint8_t *)runtime->buffers.weights.addr;
    memcpy(weight_cursor, cursor, request.wq_bytes);
    wq_buffer.addr = weight_cursor;
    wq_buffer.bytes = request.wq_bytes;
    cursor += request.wq_bytes;
    weight_cursor += request.wq_bytes;

    memcpy(weight_cursor, cursor, request.wk_bytes);
    wk_buffer.addr = weight_cursor;
    wk_buffer.bytes = request.wk_bytes;
    cursor += request.wk_bytes;
    weight_cursor += request.wk_bytes;

    memcpy(weight_cursor, cursor, request.wv_bytes);
    wv_buffer.addr = weight_cursor;
    wv_buffer.bytes = request.wv_bytes;
    cursor += request.wv_bytes;
    weight_cursor += request.wv_bytes;

    memcpy(weight_cursor, cursor, request.bq_bytes);
    bq_buffer.addr = weight_cursor;
    bq_buffer.bytes = request.bq_bytes;
    cursor += request.bq_bytes;
    weight_cursor += request.bq_bytes;

    memcpy(weight_cursor, cursor, request.bk_bytes);
    bk_buffer.addr = weight_cursor;
    bk_buffer.bytes = request.bk_bytes;
    cursor += request.bk_bytes;
    weight_cursor += request.bk_bytes;

    memcpy(weight_cursor, cursor, request.bv_bytes);
    bv_buffer.addr = weight_cursor;
    bv_buffer.bytes = request.bv_bytes;

    x_buffer.addr = runtime->buffers.activation_a.addr;
    x_buffer.bytes = request.x_bytes;
    q_buffer.addr = runtime->buffers.output.addr;
    q_buffer.bytes = q_bytes;
    k_buffer.addr = runtime->buffers.workspace.addr;
    k_buffer.bytes = k_bytes;
    v_buffer.addr = (uint8_t *)runtime->buffers.workspace.addr + k_bytes;
    v_buffer.bytes = v_bytes;

    params.row_count = request.row_count;
    params.hidden_size = request.hidden_size;
    params.num_heads = request.num_heads;
    params.num_kv_heads = request.num_kv_heads;
    params.head_dim = request.head_dim;

    runtime_hw_timer_start(&hw_start);
    status = op_qkv_projection_run(
        &x_buffer,
        &wq_buffer,
        &wk_buffer,
        &wv_buffer,
        &bq_buffer,
        &bk_buffer,
        &bv_buffer,
        &q_buffer,
        &k_buffer,
        &v_buffer,
        &params);
    runtime_hw_timer_stop(hw_start, hw_time_us);
    if (status != FPGA_STATUS_OK) {
        return status;
    }

    response.q_bytes = q_bytes;
    response.k_bytes = k_bytes;
    response.v_bytes = v_bytes;
    memcpy(response_payload, &response, sizeof(response));
    *response_payload_bytes = sizeof(response);
    memcpy(response_payload + *response_payload_bytes, q_buffer.addr, q_bytes);
    *response_payload_bytes += q_bytes;
    memcpy(response_payload + *response_payload_bytes, k_buffer.addr, k_bytes);
    *response_payload_bytes += k_bytes;
    memcpy(response_payload + *response_payload_bytes, v_buffer.addr, v_bytes);
    *response_payload_bytes += v_bytes;
    return FPGA_STATUS_OK;
}

static fpga_status_t dispatch_rope(
    fpga_runtime_t *runtime,
    const uint8_t *payload,
    uint32_t payload_bytes,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes,
    uint32_t *hw_time_us)
{
    rope_request_payload_t request;
    rope_response_payload_t response;
    rope_params_t params;
    fpga_buffer_t q_input_buffer;
    fpga_buffer_t k_input_buffer;
    fpga_buffer_t rope_table_buffer;
    fpga_buffer_t q_output_buffer;
    fpga_buffer_t k_output_buffer;
    const uint8_t *cursor;
    uint8_t *workspace_base;
    uint32_t expected_q_bytes;
    uint32_t expected_k_bytes;
    uint32_t expected_table_bytes;
    uint32_t expected_payload_bytes;
    fpga_status_t status;
    fpga_runtime_tick_t hw_start;

    if (payload == 0 || payload_bytes < sizeof(request)) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    memcpy(&request, payload, sizeof(request));
    if (request.token_count == 0U ||
        request.token_count > ROPE_MAX_TOKEN_COUNT ||
        request.num_heads != ROPE_NUM_HEADS ||
        request.num_kv_heads != ROPE_NUM_KV_HEADS ||
        request.head_dim != ROPE_HEAD_DIM) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    expected_q_bytes = request.token_count * ROPE_NUM_HEADS * ROPE_HEAD_DIM * ROPE_BF16_BYTES;
    expected_k_bytes = request.token_count * ROPE_NUM_KV_HEADS * ROPE_HEAD_DIM * ROPE_BF16_BYTES;
    expected_table_bytes = request.token_count * ROPE_HEAD_DIM * ROPE_BF16_BYTES;
    expected_payload_bytes =
        sizeof(request) +
        request.q_bytes +
        request.k_bytes +
        request.cos_bytes +
        request.sin_bytes;
    if (request.q_bytes != expected_q_bytes ||
        request.k_bytes != expected_k_bytes ||
        request.cos_bytes != expected_table_bytes ||
        request.sin_bytes != expected_table_bytes ||
        payload_bytes != expected_payload_bytes ||
        request.q_bytes > runtime->buffers.activation_a.bytes ||
        request.k_bytes > runtime->buffers.activation_b.bytes ||
        request.q_bytes > runtime->buffers.output.bytes ||
        request.cos_bytes + request.sin_bytes + request.k_bytes > runtime->buffers.workspace.bytes ||
        sizeof(response) + request.q_bytes + request.k_bytes > response_payload_capacity) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    cursor = payload + sizeof(request);
    workspace_base = (uint8_t *)runtime->buffers.workspace.addr;
    memcpy(runtime->buffers.activation_a.addr, cursor, request.q_bytes);
    cursor += request.q_bytes;
    memcpy(runtime->buffers.activation_b.addr, cursor, request.k_bytes);
    cursor += request.k_bytes;
    memcpy(workspace_base, cursor, request.cos_bytes);
    cursor += request.cos_bytes;
    memcpy(workspace_base + request.cos_bytes, cursor, request.sin_bytes);

    q_input_buffer.addr = runtime->buffers.activation_a.addr;
    q_input_buffer.bytes = request.q_bytes;
    k_input_buffer.addr = runtime->buffers.activation_b.addr;
    k_input_buffer.bytes = request.k_bytes;
    rope_table_buffer.addr = workspace_base;
    rope_table_buffer.bytes = request.cos_bytes + request.sin_bytes;
    q_output_buffer.addr = runtime->buffers.output.addr;
    q_output_buffer.bytes = request.q_bytes;
    k_output_buffer.addr = workspace_base + request.cos_bytes + request.sin_bytes;
    k_output_buffer.bytes = request.k_bytes;
    params.token_count = request.token_count;
    params.num_heads = request.num_heads;
    params.num_kv_heads = request.num_kv_heads;
    params.head_dim = request.head_dim;
    params.position_offset = 0U;

    runtime_hw_timer_start(&hw_start);
    status = op_rope_run(
        &q_input_buffer,
        &k_input_buffer,
        &rope_table_buffer,
        &q_output_buffer,
        &k_output_buffer,
        &params);
    runtime_hw_timer_stop(hw_start, hw_time_us);
    if (status != FPGA_STATUS_OK) {
        return status;
    }

    response.q_bytes = request.q_bytes;
    response.k_bytes = request.k_bytes;
    memcpy(response_payload, &response, sizeof(response));
    *response_payload_bytes = sizeof(response);
    memcpy(response_payload + *response_payload_bytes, q_output_buffer.addr, request.q_bytes);
    *response_payload_bytes += request.q_bytes;
    memcpy(response_payload + *response_payload_bytes, k_output_buffer.addr, request.k_bytes);
    *response_payload_bytes += request.k_bytes;
    return FPGA_STATUS_OK;
}

static fpga_status_t dispatch_qk_softmax(
    fpga_runtime_t *runtime,
    const uint8_t *payload,
    uint32_t payload_bytes,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes,
    uint32_t *hw_time_us)
{
    qk_softmax_request_payload_t request;
    qk_softmax_response_payload_t response;
    qk_softmax_params_t params;
    fpga_buffer_t q_input_buffer;
    fpga_buffer_t k_input_buffer;
    fpga_buffer_t v_input_buffer;
    fpga_buffer_t context_output_buffer;
    fpga_buffer_t weights_output_buffer;
    const uint8_t *cursor;
    uint8_t *workspace_base;
    uint32_t expected_q_bytes;
    uint32_t expected_kv_bytes;
    uint32_t expected_context_bytes;
    uint32_t expected_weights_bytes;
    uint32_t expected_payload_bytes;
    fpga_status_t status;
    fpga_runtime_tick_t hw_start;

    if (payload == 0 || payload_bytes < sizeof(request)) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    memcpy(&request, payload, sizeof(request));
    if (request.query_len == 0U ||
        request.query_len > QK_MAX_QUERY_LEN ||
        request.key_len == 0U ||
        request.key_len > QK_MAX_CACHE_LEN ||
        request.num_heads != QK_NUM_HEADS ||
        request.num_kv_heads != QK_NUM_KV_HEADS ||
        request.head_dim != QK_HEAD_DIM ||
        (request.flags & ~QK_FLAG_CAUSAL) != 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    expected_q_bytes = QK_NUM_HEADS * request.query_len * QK_HEAD_DIM * QK_BF16_BYTES;
    expected_kv_bytes = QK_NUM_KV_HEADS * request.key_len * QK_HEAD_DIM * QK_BF16_BYTES;
    expected_context_bytes = expected_q_bytes;
    expected_weights_bytes = QK_NUM_HEADS * request.query_len * request.key_len * QK_BF16_BYTES;
    expected_payload_bytes =
        sizeof(request) +
        request.q_bytes +
        request.k_bytes +
        request.v_bytes;
    if (request.q_bytes != expected_q_bytes ||
        request.k_bytes != expected_kv_bytes ||
        request.v_bytes != expected_kv_bytes ||
        payload_bytes != expected_payload_bytes ||
        request.q_bytes > runtime->buffers.activation_a.bytes ||
        request.k_bytes > runtime->buffers.activation_b.bytes ||
        request.v_bytes + expected_weights_bytes > runtime->buffers.workspace.bytes ||
        expected_context_bytes > runtime->buffers.output.bytes ||
        sizeof(response) + expected_context_bytes + expected_weights_bytes > response_payload_capacity) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    cursor = payload + sizeof(request);
    workspace_base = (uint8_t *)runtime->buffers.workspace.addr;
    memcpy(runtime->buffers.activation_a.addr, cursor, request.q_bytes);
    cursor += request.q_bytes;
    memcpy(runtime->buffers.activation_b.addr, cursor, request.k_bytes);
    cursor += request.k_bytes;
    memcpy(workspace_base, cursor, request.v_bytes);

    q_input_buffer.addr = runtime->buffers.activation_a.addr;
    q_input_buffer.bytes = request.q_bytes;
    k_input_buffer.addr = runtime->buffers.activation_b.addr;
    k_input_buffer.bytes = request.k_bytes;
    v_input_buffer.addr = workspace_base;
    v_input_buffer.bytes = request.v_bytes;
    context_output_buffer.addr = runtime->buffers.output.addr;
    context_output_buffer.bytes = expected_context_bytes;
    weights_output_buffer.addr = workspace_base + request.v_bytes;
    weights_output_buffer.bytes = expected_weights_bytes;
    params.query_len = request.query_len;
    params.key_len = request.key_len;
    params.num_heads = request.num_heads;
    params.num_kv_heads = request.num_kv_heads;
    params.head_dim = request.head_dim;
    params.scale_bits = 0U;
    params.causal = (request.flags & QK_FLAG_CAUSAL) ? 1U : 0U;

    runtime_hw_timer_start(&hw_start);
    status = op_qk_softmax_attention_run(
        &q_input_buffer,
        &k_input_buffer,
        &v_input_buffer,
        &context_output_buffer,
        &weights_output_buffer,
        &params);
    runtime_hw_timer_stop(hw_start, hw_time_us);
    if (status != FPGA_STATUS_OK) {
        return status;
    }

    response.context_bytes = expected_context_bytes;
    response.weights_bytes = expected_weights_bytes;
    memcpy(response_payload, &response, sizeof(response));
    *response_payload_bytes = sizeof(response);
    memcpy(response_payload + *response_payload_bytes, context_output_buffer.addr, expected_context_bytes);
    *response_payload_bytes += expected_context_bytes;
    memcpy(response_payload + *response_payload_bytes, weights_output_buffer.addr, expected_weights_bytes);
    *response_payload_bytes += expected_weights_bytes;
    return FPGA_STATUS_OK;
}

static fpga_status_t dispatch_attention_out_proj(
    fpga_runtime_t *runtime,
    const uint8_t *payload,
    uint32_t payload_bytes,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes,
    uint32_t *hw_time_us)
{
    attention_out_proj_request_payload_t request;
    fpga_buffer_t x_buffer;
    fpga_buffer_t weight_buffer;
    fpga_buffer_t output_buffer;
    attention_out_proj_params_t params;
    const uint8_t *weight_payload;
    uint32_t expected_x_bytes;
    uint32_t expected_weight_bytes;
    uint32_t expected_payload_bytes;
    fpga_status_t status;
    fpga_runtime_tick_t hw_start;

    if (payload == 0 || payload_bytes < sizeof(request)) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    memcpy(&request, payload, sizeof(request));
    if (request.row_count == 0U || request.hidden_size != FPGA_HIDDEN_SIZE) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    expected_x_bytes = request.row_count * request.hidden_size * FPGA_BF16_BYTES;
    expected_weight_bytes = request.hidden_size * request.hidden_size * FPGA_BF16_BYTES;
    expected_payload_bytes = sizeof(request) + request.x_bytes + request.weight_bytes;
    if (request.x_bytes != expected_x_bytes ||
        request.weight_bytes != expected_weight_bytes ||
        payload_bytes != expected_payload_bytes ||
        request.x_bytes > runtime->buffers.activation_a.bytes ||
        request.weight_bytes > runtime->buffers.weights.bytes ||
        request.x_bytes > runtime->buffers.output.bytes ||
        request.x_bytes > response_payload_capacity) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    weight_payload = payload + sizeof(request) + request.x_bytes;
    memcpy(runtime->buffers.activation_a.addr, payload + sizeof(request), request.x_bytes);
    memcpy(runtime->buffers.weights.addr, weight_payload, request.weight_bytes);

    x_buffer.addr = runtime->buffers.activation_a.addr;
    x_buffer.bytes = request.x_bytes;
    weight_buffer.addr = runtime->buffers.weights.addr;
    weight_buffer.bytes = request.weight_bytes;
    output_buffer.addr = runtime->buffers.output.addr;
    output_buffer.bytes = request.x_bytes;
    params.row_count = request.row_count;
    params.hidden_size = request.hidden_size;

    runtime_hw_timer_start(&hw_start);
    status = op_attention_out_proj_run(&x_buffer, &weight_buffer, &output_buffer, &params);
    runtime_hw_timer_stop(hw_start, hw_time_us);
    if (status != FPGA_STATUS_OK) {
        return status;
    }
    memcpy(response_payload, runtime->buffers.output.addr, request.x_bytes);
    *response_payload_bytes = request.x_bytes;
    return FPGA_STATUS_OK;
}

static fpga_status_t dispatch_add(
    fpga_runtime_t *runtime,
    const uint8_t *payload,
    uint32_t payload_bytes,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes,
    uint32_t *hw_time_us)
{
    add_request_payload_t request;
    fpga_buffer_t input0_buffer;
    fpga_buffer_t input1_buffer;
    fpga_buffer_t output_buffer;
    add_params_t params;
    const uint8_t *input1_payload;
    uint32_t expected_bytes;
    uint32_t expected_payload_bytes;
    fpga_status_t status;
    fpga_runtime_tick_t hw_start;

    if (payload == 0 || payload_bytes < sizeof(request)) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    memcpy(&request, payload, sizeof(request));
    if (request.row_count == 0U || request.hidden_size != FPGA_HIDDEN_SIZE) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    expected_bytes = request.row_count * request.hidden_size * FPGA_BF16_BYTES;
    expected_payload_bytes = sizeof(request) + request.input0_bytes + request.input1_bytes;
    if (request.input0_bytes != expected_bytes ||
        request.input1_bytes != expected_bytes ||
        payload_bytes != expected_payload_bytes ||
        request.input0_bytes > runtime->buffers.activation_a.bytes ||
        request.input1_bytes > runtime->buffers.activation_b.bytes ||
        expected_bytes > runtime->buffers.output.bytes ||
        expected_bytes > response_payload_capacity) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    input1_payload = payload + sizeof(request) + request.input0_bytes;
    memcpy(runtime->buffers.activation_a.addr, payload + sizeof(request), request.input0_bytes);
    memcpy(runtime->buffers.activation_b.addr, input1_payload, request.input1_bytes);

    input0_buffer.addr = runtime->buffers.activation_a.addr;
    input0_buffer.bytes = request.input0_bytes;
    input1_buffer.addr = runtime->buffers.activation_b.addr;
    input1_buffer.bytes = request.input1_bytes;
    output_buffer.addr = runtime->buffers.output.addr;
    output_buffer.bytes = expected_bytes;
    params.element_count = request.row_count * request.hidden_size;

    runtime_hw_timer_start(&hw_start);
    status = op_add_run(&input0_buffer, &input1_buffer, &output_buffer, &params);
    runtime_hw_timer_stop(hw_start, hw_time_us);
    if (status != FPGA_STATUS_OK) {
        return status;
    }
    memcpy(response_payload, runtime->buffers.output.addr, expected_bytes);
    *response_payload_bytes = expected_bytes;
    return FPGA_STATUS_OK;
}

static fpga_status_t dispatch_swiglu_mlp(
    fpga_runtime_t *runtime,
    const uint8_t *payload,
    uint32_t payload_bytes,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes,
    uint32_t *hw_time_us)
{
    swiglu_mlp_request_payload_t request;
    swiglu_mlp_response_payload_t response;
    const uint8_t *input_payload;
    const uint8_t *gate_payload;
    const uint8_t *up_payload;
    const uint8_t *down_payload;
    uint8_t *weight_base;
    fpga_buffer_t input_buffer;
    fpga_buffer_t gate_buffer;
    fpga_buffer_t up_buffer;
    fpga_buffer_t down_buffer;
    fpga_buffer_t output_buffer;
    swiglu_mlp_params_t params;
    fpga_status_t status;
    fpga_runtime_tick_t hw_start;
    uint32_t expected_input_bytes;
    uint32_t expected_output_bytes;
    uint32_t expected_payload_bytes;
    uint32_t has_no_weights;
    uint32_t has_full_weights;

    if (payload == 0 || payload_bytes < sizeof(request)) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    memcpy(&request, payload, sizeof(request));
    if (request.layer_id >= SWIGLU_MLP_LAYERS ||
        request.row_count == 0U ||
        request.row_count > SWIGLU_MLP_FIXED_ROWS ||
        request.hidden_size != SWIGLU_MLP_HIDDEN_SIZE ||
        request.intermediate_size != SWIGLU_MLP_INTERMEDIATE_SIZE ||
        request.flags != 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    expected_input_bytes =
        request.row_count * SWIGLU_MLP_HIDDEN_SIZE * SWIGLU_MLP_FP16_BYTES;
    expected_output_bytes =
        request.row_count * SWIGLU_MLP_HIDDEN_SIZE * SWIGLU_MLP_FP32_BYTES;
    has_no_weights =
        request.gate_weight_bytes == 0U &&
        request.up_weight_bytes == 0U &&
        request.down_weight_bytes == 0U;
    has_full_weights =
        request.gate_weight_bytes == SWIGLU_MLP_GATE_WEIGHT_BYTES &&
        request.up_weight_bytes == SWIGLU_MLP_UP_WEIGHT_BYTES &&
        request.down_weight_bytes == SWIGLU_MLP_DOWN_WEIGHT_BYTES;
    if (request.input_bytes != expected_input_bytes ||
        (!has_no_weights && !has_full_weights)) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    expected_payload_bytes =
        sizeof(request) +
        request.input_bytes +
        request.gate_weight_bytes +
        request.up_weight_bytes +
        request.down_weight_bytes;
    if (payload_bytes != expected_payload_bytes ||
        SWIGLU_MLP_FIXED_INPUT_BYTES > runtime->buffers.activation_a.bytes ||
        SWIGLU_MLP_FIXED_OUTPUT_BYTES > runtime->buffers.output.bytes ||
        SWIGLU_MLP_ALL_WEIGHT_BYTES > runtime->buffers.weights.bytes ||
        sizeof(response) + expected_output_bytes > response_payload_capacity) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (has_no_weights &&
        (g_swiglu_mlp_weights_valid == 0U ||
         g_swiglu_mlp_cached_layer != request.layer_id)) {
        return FPGA_STATUS_BAD_REQUEST;
    }

#ifdef XILINX_STANDALONE
    xil_printf(
        "[SwiGLU] request layer=%lu rows=%lu payload=%lu input=%lu gate=%lu up=%lu down=%lu cached=%lu\r\n",
        (unsigned long)request.layer_id,
        (unsigned long)request.row_count,
        (unsigned long)payload_bytes,
        (unsigned long)request.input_bytes,
        (unsigned long)request.gate_weight_bytes,
        (unsigned long)request.up_weight_bytes,
        (unsigned long)request.down_weight_bytes,
        (unsigned long)has_no_weights);
#endif

    input_payload = payload + sizeof(request);
    gate_payload = input_payload + request.input_bytes;
    up_payload = gate_payload + request.gate_weight_bytes;
    down_payload = up_payload + request.up_weight_bytes;
    memcpy(runtime->buffers.activation_a.addr, input_payload, request.input_bytes);
    if (request.input_bytes < SWIGLU_MLP_FIXED_INPUT_BYTES) {
        memset(
            (uint8_t *)runtime->buffers.activation_a.addr + request.input_bytes,
            0,
            SWIGLU_MLP_FIXED_INPUT_BYTES - request.input_bytes);
    }

    weight_base = (uint8_t *)runtime->buffers.weights.addr;
    if (has_full_weights) {
        memcpy(weight_base, gate_payload, SWIGLU_MLP_GATE_WEIGHT_BYTES);
        memcpy(
            weight_base + SWIGLU_MLP_GATE_WEIGHT_BYTES,
            up_payload,
            SWIGLU_MLP_UP_WEIGHT_BYTES);
        memcpy(
            weight_base +
                SWIGLU_MLP_GATE_WEIGHT_BYTES +
                SWIGLU_MLP_UP_WEIGHT_BYTES,
            down_payload,
            SWIGLU_MLP_DOWN_WEIGHT_BYTES);
        g_swiglu_mlp_cached_layer = request.layer_id;
        g_swiglu_mlp_weights_valid = 1U;
#ifdef XILINX_STANDALONE
        xil_printf(
            "[SwiGLU] weights copied layer=%lu bytes=%lu\r\n",
            (unsigned long)request.layer_id,
            (unsigned long)SWIGLU_MLP_ALL_WEIGHT_BYTES);
#endif
    }
    memset(runtime->buffers.output.addr, 0, SWIGLU_MLP_FIXED_OUTPUT_BYTES);

    input_buffer.addr = runtime->buffers.activation_a.addr;
    input_buffer.bytes = SWIGLU_MLP_FIXED_INPUT_BYTES;
    gate_buffer.addr = weight_base;
    gate_buffer.bytes = SWIGLU_MLP_GATE_WEIGHT_BYTES;
    up_buffer.addr = weight_base + SWIGLU_MLP_GATE_WEIGHT_BYTES;
    up_buffer.bytes = SWIGLU_MLP_UP_WEIGHT_BYTES;
    down_buffer.addr =
        weight_base +
        SWIGLU_MLP_GATE_WEIGHT_BYTES +
        SWIGLU_MLP_UP_WEIGHT_BYTES;
    down_buffer.bytes = SWIGLU_MLP_DOWN_WEIGHT_BYTES;
    output_buffer.addr = runtime->buffers.output.addr;
    output_buffer.bytes = SWIGLU_MLP_FIXED_OUTPUT_BYTES;
    params.row_count = request.row_count;
    params.hidden_size = request.hidden_size;
    params.intermediate_size = request.intermediate_size;

    runtime_hw_timer_start(&hw_start);
    status = op_swiglu_mlp_run(
        &input_buffer,
        &gate_buffer,
        &up_buffer,
        &down_buffer,
        &output_buffer,
        &params);
    runtime_hw_timer_stop(hw_start, hw_time_us);
    if (status != FPGA_STATUS_OK) {
#ifdef XILINX_STANDALONE
        xil_printf(
            "[SwiGLU] op failed status=%lu layer=%lu rows=%lu\r\n",
            (unsigned long)status,
            (unsigned long)request.layer_id,
            (unsigned long)request.row_count);
#endif
        return status;
    }

    response.row_count = request.row_count;
    response.output_bytes = expected_output_bytes;
    memcpy(response_payload, &response, sizeof(response));
    memcpy(
        response_payload + sizeof(response),
        runtime->buffers.output.addr,
        expected_output_bytes);
    *response_payload_bytes = sizeof(response) + expected_output_bytes;
#ifdef XILINX_STANDALONE
    xil_printf(
        "[SwiGLU] response layer=%lu rows=%lu output=%lu\r\n",
        (unsigned long)request.layer_id,
        (unsigned long)request.row_count,
        (unsigned long)expected_output_bytes);
#endif
    return FPGA_STATUS_OK;
}

static void fill_lm_head_response(
    lm_head_response_payload_t *response,
    uint32_t status,
    uint32_t selected_token,
    uint32_t selected_score_bits,
    uint32_t logits_bytes,
    const lm_head_state_t *state,
    uint32_t fallback_hidden_size,
    uint32_t fallback_vocab_size)
{
    uint32_t hidden_size = fallback_hidden_size;
    uint32_t vocab_size = fallback_vocab_size;
    uint64_t weight_bytes = 0ULL;

    if (state != 0) {
        if (state->hidden_size != 0U) {
            hidden_size = state->hidden_size;
        }
        if (state->vocab_size != 0U) {
            vocab_size = state->vocab_size;
        }
        weight_bytes = state->ready != 0U ? state->total_bytes : state->next_offset;
    }

    response->status = status;
    response->selected_token = selected_token;
    response->selected_score_bits = selected_score_bits;
    response->logits_bytes = logits_bytes;
    response->hidden_size = hidden_size;
    response->vocab_size = vocab_size;
    response->weight_bytes = weight_bytes;
}

static void fill_embedding_response(
    embedding_response_payload_t *response,
    uint32_t status,
    uint32_t token_count,
    uint32_t output_bytes,
    const embedding_state_t *state,
    uint32_t fallback_hidden_size,
    uint32_t fallback_vocab_size)
{
    uint32_t hidden_size = fallback_hidden_size;
    uint32_t vocab_size = fallback_vocab_size;
    uint64_t weight_bytes = 0ULL;

    if (state != 0) {
        if (state->hidden_size != 0U) {
            hidden_size = state->hidden_size;
        }
        if (state->vocab_size != 0U) {
            vocab_size = state->vocab_size;
        }
        weight_bytes = state->ready != 0U ? state->total_bytes : state->next_offset;
    }

    response->status = status;
    response->token_count = token_count;
    response->hidden_size = hidden_size;
    response->vocab_size = vocab_size;
    response->output_bytes = output_bytes;
    response->weight_bytes = weight_bytes;
}

static fpga_status_t dispatch_embedding(
    fpga_runtime_t *runtime,
    const uint8_t *payload,
    uint32_t payload_bytes,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes,
    uint32_t *hw_time_us)
{
    embedding_request_payload_t request;
    embedding_response_payload_t response;
    embedding_state_t state;
    fpga_status_t status;
    fpga_runtime_tick_t hw_start;

    if (runtime == 0 || payload == 0 || payload_bytes < sizeof(request) ||
        response_payload == 0 || response_payload_bytes == 0 ||
        sizeof(response) > response_payload_capacity) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    memcpy(&request, payload, sizeof(request));
    op_embedding_get_state(&state);
    *response_payload_bytes = 0U;

    if (request.command == EMBEDDING_COMMAND_QUERY_STATUS) {
        fill_embedding_response(
            &response,
            state.ready != 0U ? EMBEDDING_STATUS_OK : EMBEDDING_STATUS_NOT_READY,
            0U,
            0U,
            &state,
            EMBEDDING_HIDDEN_SIZE,
            EMBEDDING_VOCAB_SIZE);
        memcpy(response_payload, &response, sizeof(response));
        *response_payload_bytes = sizeof(response);
        return FPGA_STATUS_OK;
    }

    if (request.hidden_size != EMBEDDING_HIDDEN_SIZE ||
        request.vocab_size != EMBEDDING_VOCAB_SIZE ||
        request.reserved0 != 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    if (request.command == EMBEDDING_COMMAND_LOAD_WEIGHT) {
        fpga_buffer_t chunk;
        embedding_weight_params_t params;
        const uint32_t expected_payload_bytes = sizeof(request) + request.data0_bytes;

        if (request.token_count != 0U ||
            request.data0_bytes == 0U ||
            payload_bytes != expected_payload_bytes) {
            return FPGA_STATUS_BAD_REQUEST;
        }

        chunk.addr = (void *)(payload + sizeof(request));
        chunk.bytes = request.data0_bytes;
        params.flags = request.flags;
        params.hidden_size = request.hidden_size;
        params.vocab_size = request.vocab_size;
        params.total_bytes = request.weight_total_bytes;
        params.offset = request.weight_offset;

        status = op_embedding_load_weight(&chunk, &params);
        if (status != FPGA_STATUS_OK) {
            return status;
        }
        op_embedding_get_state(&state);
        fill_embedding_response(
            &response,
            state.ready != 0U ? EMBEDDING_STATUS_OK : EMBEDDING_STATUS_NOT_READY,
            0U,
            0U,
            &state,
            request.hidden_size,
            request.vocab_size);
        memcpy(response_payload, &response, sizeof(response));
        *response_payload_bytes = sizeof(response);
        return FPGA_STATUS_OK;
    }

    if (request.command == EMBEDDING_COMMAND_RUN_TOKENS) {
        const uint8_t *token_payload = payload + sizeof(request);
        const uint32_t expected_token_bytes = request.token_count * EMBEDDING_TOKEN_ID_BYTES;
        const uint32_t expected_output_bytes =
            request.token_count * request.hidden_size * EMBEDDING_ELEMENT_BYTES;
        const uint32_t expected_payload_bytes = sizeof(request) + request.data0_bytes;
        fpga_buffer_t token_buffer;
        fpga_buffer_t output_buffer;
        embedding_params_t params;

        if (request.token_count == 0U ||
            request.token_count > EMBEDDING_MAX_TOKENS ||
            request.data0_bytes != expected_token_bytes ||
            payload_bytes != expected_payload_bytes ||
            request.data0_bytes > runtime->buffers.activation_a.bytes ||
            expected_output_bytes > runtime->buffers.output.bytes) {
            return FPGA_STATUS_BAD_REQUEST;
        }

        memcpy(runtime->buffers.activation_a.addr, token_payload, request.data0_bytes);
        token_buffer.addr = runtime->buffers.activation_a.addr;
        token_buffer.bytes = request.data0_bytes;
        output_buffer.addr = runtime->buffers.output.addr;
        output_buffer.bytes = runtime->buffers.output.bytes;

        params.token_count = request.token_count;
        params.hidden_size = request.hidden_size;
        params.vocab_size = request.vocab_size;
        params.output_bytes = 0U;
        params.status = EMBEDDING_STATUS_ERROR;

        runtime_hw_timer_start(&hw_start);
        status = op_embedding_run(&token_buffer, &output_buffer, &params);
        runtime_hw_timer_stop(hw_start, hw_time_us);
        if (status != FPGA_STATUS_OK) {
            return status;
        }
        op_embedding_get_state(&state);
        if (sizeof(response) + params.output_bytes > response_payload_capacity) {
            return FPGA_STATUS_BAD_REQUEST;
        }
        fill_embedding_response(
            &response,
            params.status,
            request.token_count,
            params.output_bytes,
            &state,
            request.hidden_size,
            request.vocab_size);
        memcpy(response_payload, &response, sizeof(response));
        *response_payload_bytes = sizeof(response);
        if (params.output_bytes != 0U) {
            memcpy(response_payload + *response_payload_bytes, runtime->buffers.output.addr, params.output_bytes);
            *response_payload_bytes += params.output_bytes;
        }
        return FPGA_STATUS_OK;
    }

    return FPGA_STATUS_BAD_REQUEST;
}

static fpga_status_t dispatch_lm_head(
    fpga_runtime_t *runtime,
    const uint8_t *payload,
    uint32_t payload_bytes,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes,
    uint32_t *hw_time_us)
{
    lm_head_request_payload_t request;
    lm_head_response_payload_t response;
    lm_head_state_t state;
    fpga_status_t status;
    fpga_runtime_tick_t hw_start;

    if (payload == 0 || payload_bytes < sizeof(request) ||
        response_payload == 0 || response_payload_bytes == 0 ||
        sizeof(response) > response_payload_capacity) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    memcpy(&request, payload, sizeof(request));
    op_lm_head_get_state(&state);
    *response_payload_bytes = 0U;

    if (request.command == LM_HEAD_COMMAND_QUERY_STATUS) {
        fill_lm_head_response(
            &response,
            state.ready != 0U ? LM_HEAD_STATUS_OK : LM_HEAD_STATUS_NOT_READY,
            0U,
            0U,
            0U,
            &state,
            LM_HEAD_HIDDEN_SIZE,
            LM_HEAD_VOCAB_SIZE);
        memcpy(response_payload, &response, sizeof(response));
        *response_payload_bytes = sizeof(response);
        return FPGA_STATUS_OK;
    }

    if (request.hidden_size != LM_HEAD_HIDDEN_SIZE ||
        request.vocab_size != LM_HEAD_VOCAB_SIZE) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    if (request.command == LM_HEAD_COMMAND_LOAD_WEIGHT) {
        fpga_buffer_t chunk;
        lm_head_weight_params_t params;
        const uint32_t expected_payload_bytes = sizeof(request) + request.data0_bytes;

        if (request.data0_bytes == 0U ||
            request.data1_bytes != 0U ||
            payload_bytes != expected_payload_bytes) {
            return FPGA_STATUS_BAD_REQUEST;
        }

        chunk.addr = (void *)(payload + sizeof(request));
        chunk.bytes = request.data0_bytes;
        params.flags = request.flags;
        params.hidden_size = request.hidden_size;
        params.vocab_size = request.vocab_size;
        params.total_bytes = request.weight_total_bytes;
        params.offset = request.weight_offset;

        status = op_lm_head_load_weight(&chunk, &params);
        if (status != FPGA_STATUS_OK) {
            return status;
        }
        op_lm_head_get_state(&state);
        fill_lm_head_response(
            &response,
            state.ready != 0U ? LM_HEAD_STATUS_OK : LM_HEAD_STATUS_NOT_READY,
            0U,
            0U,
            0U,
            &state,
            request.hidden_size,
            request.vocab_size);
        memcpy(response_payload, &response, sizeof(response));
        *response_payload_bytes = sizeof(response);
        return FPGA_STATUS_OK;
    }

    if (request.command == LM_HEAD_COMMAND_RUN_TOKEN) {
        const uint8_t *hidden_payload = payload + sizeof(request);
        const uint8_t *history_payload = hidden_payload + request.data0_bytes;
        const uint32_t expected_hidden_bytes = request.hidden_size * 2U;
        const uint32_t expected_history_bytes = request.history_words * 4U;
        const uint32_t expected_payload_bytes = sizeof(request) + request.data0_bytes + request.data1_bytes;
        fpga_buffer_t hidden_buffer;
        fpga_buffer_t history_buffer;
        fpga_buffer_t logits_buffer;
        lm_head_params_t params;

        if (request.data0_bytes != expected_hidden_bytes ||
            request.data1_bytes != expected_history_bytes ||
            payload_bytes != expected_payload_bytes ||
            request.data0_bytes > runtime->buffers.activation_a.bytes ||
            request.data1_bytes > runtime->buffers.workspace.bytes ||
            LM_HEAD_LOGITS_BYTES > runtime->buffers.output.bytes) {
            return FPGA_STATUS_BAD_REQUEST;
        }

        memcpy(runtime->buffers.activation_a.addr, hidden_payload, request.data0_bytes);
        if (request.data1_bytes != 0U) {
            memcpy(runtime->buffers.workspace.addr, history_payload, request.data1_bytes);
        }

        hidden_buffer.addr = runtime->buffers.activation_a.addr;
        hidden_buffer.bytes = request.data0_bytes;
        history_buffer.addr = runtime->buffers.workspace.addr;
        history_buffer.bytes = request.data1_bytes;
        logits_buffer.addr = runtime->buffers.output.addr;
        logits_buffer.bytes = runtime->buffers.output.bytes;

        params.flags = request.flags;
        params.hidden_size = request.hidden_size;
        params.vocab_size = request.vocab_size;
        params.repetition_penalty_bits = request.repetition_penalty_bits;
        params.history_words = request.history_words;
        params.selected_token = 0U;
        params.selected_score_bits = 0U;
        params.logits_bytes = 0U;
        params.status = LM_HEAD_STATUS_ERROR;

        runtime_hw_timer_start(&hw_start);
        status = op_lm_head_run(&hidden_buffer, &history_buffer, &logits_buffer, &params);
        runtime_hw_timer_stop(hw_start, hw_time_us);
        if (status != FPGA_STATUS_OK) {
            return status;
        }
        op_lm_head_get_state(&state);
        if (sizeof(response) + params.logits_bytes > response_payload_capacity) {
            return FPGA_STATUS_BAD_REQUEST;
        }
        fill_lm_head_response(
            &response,
            params.status,
            params.selected_token,
            params.selected_score_bits,
            params.logits_bytes,
            &state,
            request.hidden_size,
            request.vocab_size);
        memcpy(response_payload, &response, sizeof(response));
        *response_payload_bytes = sizeof(response);
        if (params.logits_bytes != 0U) {
            memcpy(response_payload + *response_payload_bytes, runtime->buffers.output.addr, params.logits_bytes);
            *response_payload_bytes += params.logits_bytes;
        }
        return FPGA_STATUS_OK;
    }

    return FPGA_STATUS_BAD_REQUEST;
}

fpga_status_t fpga_runtime_dispatch(
    fpga_runtime_t *runtime,
    const fpga_request_header_t *request,
    const uint8_t *payload,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes,
    uint32_t *hw_time_us)
{
    if (runtime == 0 || request == 0 || response_payload == 0 ||
        response_payload_bytes == 0 || hw_time_us == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    *response_payload_bytes = 0U;
    *hw_time_us = 0U;
    switch ((fpga_opcode_t)request->opcode) {
    case FPGA_OP_PING:
        return FPGA_STATUS_OK;
    case FPGA_OP_RUN_RMSNORM:
        return dispatch_rmsnorm(
            runtime,
            payload,
            request->payload_bytes,
            response_payload,
            response_payload_capacity,
            response_payload_bytes,
            hw_time_us);
    case FPGA_OP_RUN_ADD:
        return dispatch_add(
            runtime,
            payload,
            request->payload_bytes,
            response_payload,
            response_payload_capacity,
            response_payload_bytes,
            hw_time_us);
    case FPGA_OP_RUN_EMBEDDING:
        return dispatch_embedding(
            runtime,
            payload,
            request->payload_bytes,
            response_payload,
            response_payload_capacity,
            response_payload_bytes,
            hw_time_us);
    case FPGA_OP_RUN_QKV_PROJECTION:
        return dispatch_qkv_projection(
            runtime,
            payload,
            request->payload_bytes,
            response_payload,
            response_payload_capacity,
            response_payload_bytes,
            hw_time_us);
    case FPGA_OP_RUN_ROPE:
        return dispatch_rope(
            runtime,
            payload,
            request->payload_bytes,
            response_payload,
            response_payload_capacity,
            response_payload_bytes,
            hw_time_us);
    case FPGA_OP_RUN_KV_CACHE_UPDATE:
        return dispatch_kv_gqa(
            runtime,
            payload,
            request->payload_bytes,
            response_payload,
            response_payload_capacity,
            response_payload_bytes,
            hw_time_us);
    case FPGA_OP_RUN_ATTENTION_OUT_PROJ:
        return dispatch_attention_out_proj(
            runtime,
            payload,
            request->payload_bytes,
            response_payload,
            response_payload_capacity,
            response_payload_bytes,
            hw_time_us);
    case FPGA_OP_RUN_QK_SOFTMAX:
        return dispatch_qk_softmax(
            runtime,
            payload,
            request->payload_bytes,
            response_payload,
            response_payload_capacity,
            response_payload_bytes,
            hw_time_us);
    case FPGA_OP_RUN_SWIGLU_MLP:
        return dispatch_swiglu_mlp(
            runtime,
            payload,
            request->payload_bytes,
            response_payload,
            response_payload_capacity,
            response_payload_bytes,
            hw_time_us);
    case FPGA_OP_RUN_LM_HEAD:
        return dispatch_lm_head(
            runtime,
            payload,
            request->payload_bytes,
            response_payload,
            response_payload_capacity,
            response_payload_bytes,
            hw_time_us);
    default:
        return FPGA_STATUS_UNSUPPORTED;
    }
}
