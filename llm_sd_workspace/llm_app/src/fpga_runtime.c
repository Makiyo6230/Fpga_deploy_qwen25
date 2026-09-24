#include "fpga_runtime.h"

#include <string.h>

#include "fpga_model_memory_map.h"
#include "fpga_platform_config.h"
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
#include "sd_weight_store.h"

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
#define QK_MAX_CACHE_LEN KV_GQA_MAX_SEQ
#define QK_NUM_HEADS 14U
#define QK_NUM_KV_HEADS 2U
#define QK_HEAD_DIM 64U
#define QK_BF16_BYTES 2U
#define QK_FLAG_CAUSAL 0x1U
#ifndef FPGA_QK_ATTENTION_USE_PL_KV_DIRECT
#define FPGA_QK_ATTENTION_USE_PL_KV_DIRECT 1U
#endif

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

typedef struct __attribute__((packed)) {
    uint32_t layer_id;
    uint32_t row_count;
    uint32_t hidden_size;
    uint32_t eps_bits;
    uint32_t residual_bytes;
    uint32_t context_bytes;
    uint32_t flags;
} qwen_layer_tail_request_payload_t;

typedef struct __attribute__((packed)) {
    uint32_t layer_id;
    uint32_t row_count;
    uint32_t hidden_size;
    uint32_t output_bytes;
    uint32_t stage_mask;
} qwen_layer_tail_response_payload_t;

#define QWEN_LAYER_FULL_MAGIC 0x314C5751U
#define QWEN_LAYER_FULL_FLAG_LOAD_HIDDEN 0x00000001U
#define QWEN_LAYER_FULL_FLAG_RETURN_HIDDEN 0x00000002U
#define QWEN_LAYER_FULL_FLAG_RESET_KV 0x00000004U
#define QWEN_LAYER_FULL_FLAG_CAUSAL 0x00000008U
#define QWEN_LAYER_FULL_ALLOWED_FLAGS \
    (QWEN_LAYER_FULL_FLAG_LOAD_HIDDEN | QWEN_LAYER_FULL_FLAG_RETURN_HIDDEN | \
     QWEN_LAYER_FULL_FLAG_RESET_KV | QWEN_LAYER_FULL_FLAG_CAUSAL)

typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint32_t layer_id;
    uint32_t row_count;
    uint32_t hidden_size;
    uint32_t num_heads;
    uint32_t num_kv_heads;
    uint32_t head_dim;
    uint32_t cache_start;
    uint32_t cache_len;
    uint32_t eps_bits;
    uint32_t flags;
    uint32_t hidden_bytes;
    uint32_t cos_bytes;
    uint32_t sin_bytes;
} qwen_layer_full_request_payload_t;

typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint32_t layer_id;
    uint32_t row_count;
    uint32_t hidden_size;
    uint32_t cache_len;
    uint32_t output_bytes;
    uint32_t stage_mask;
    uint32_t active_slot;
} qwen_layer_full_response_payload_t;

#define QWEN_LAYER_TAIL_STAGE_ATTN_OUT 0x00000001U
#define QWEN_LAYER_TAIL_STAGE_ATTN_ADD 0x00000002U
#define QWEN_LAYER_TAIL_STAGE_POST_RMS 0x00000004U
#define QWEN_LAYER_TAIL_STAGE_SWIGLU 0x00000008U
#define QWEN_LAYER_TAIL_STAGE_MLP_ADD 0x00000010U
#define QWEN_LAYER_FULL_STAGE_INPUT_RMS 0x00000001U
#define QWEN_LAYER_FULL_STAGE_QKV 0x00000002U
#define QWEN_LAYER_FULL_STAGE_ROPE 0x00000004U
#define QWEN_LAYER_FULL_STAGE_KV_CACHE 0x00000008U
#define QWEN_LAYER_FULL_STAGE_QK 0x00000010U
#define QWEN_LAYER_FULL_STAGE_ATTN_OUT 0x00000020U
#define QWEN_LAYER_FULL_STAGE_ATTN_ADD 0x00000040U
#define QWEN_LAYER_FULL_STAGE_POST_RMS 0x00000080U
#define QWEN_LAYER_FULL_STAGE_SWIGLU 0x00000100U
#define QWEN_LAYER_FULL_STAGE_MLP_ADD 0x00000200U

static uint32_t g_swiglu_mlp_weights_valid;
static uint32_t g_swiglu_mlp_cached_layer;
static uint32_t g_qwen_layer_hidden_valid;
static uint32_t g_qwen_layer_active_slot;
static uint32_t g_qwen_layer_active_rows;
static uint32_t g_qwen_layer_use_pl_kv_direct =
    (FPGA_QK_ATTENTION_USE_PL_KV_DIRECT != 0U) ? 1U : 0U;

static uint32_t request_uses_sd_weights(uint32_t flags)
{
    return (flags & FPGA_REQ_FLAG_USE_SD_WEIGHTS) != 0U;
}

static uint32_t request_layer_id(uint32_t flags)
{
    return (flags & FPGA_REQ_FLAG_LAYER_MASK) >> FPGA_REQ_FLAG_LAYER_SHIFT;
}

static uint32_t request_weight_kind(uint32_t flags)
{
    return (flags & FPGA_REQ_FLAG_WEIGHT_KIND_MASK) >> FPGA_REQ_FLAG_WEIGHT_KIND_SHIFT;
}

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

void fpga_runtime_record_module_time(fpga_runtime_t *runtime, uint32_t module_id, uint32_t time_us)
{
    fpga_scheduler_t *scheduler;

    if (runtime == 0 || module_id >= FPGA_SCHEDULER_MODULE_COUNT) {
        return;
    }
    scheduler = &runtime->scheduler;
    if (scheduler->debug_trace_enabled == 0U) {
        return;
    }
    scheduler->module_count[module_id]++;
    scheduler->module_time_us[module_id] =
        (0xFFFFFFFFU - scheduler->module_time_us[module_id] < time_us) ?
            0xFFFFFFFFU : scheduler->module_time_us[module_id] + time_us;
}

static uint32_t runtime_elapsed_us(fpga_runtime_tick_t start)
{
    fpga_runtime_tick_t end;

    runtime_time_get(&end);
    return runtime_ticks_to_us32(end - start);
}

static void runtime_record_elapsed(
    fpga_runtime_t *runtime,
    uint32_t module_id,
    fpga_runtime_tick_t start)
{
    fpga_runtime_record_module_time(runtime, module_id, runtime_elapsed_us(start));
}

static void fp32_to_bf16_buffer(const void *src, void *dst, uint32_t element_count)
{
    const uint32_t *input = (const uint32_t *)src;
    uint16_t *output = (uint16_t *)dst;
    uint32_t i;

    for (i = 0U; i < element_count; ++i) {
        const uint32_t bits = input[i];
        const uint32_t lsb = (bits >> 16U) & 1U;
        const uint32_t rounded = bits + 0x7FFFU + lsb;
        output[i] = (uint16_t)(rounded >> 16U);
    }
}

static uint16_t bf16_to_fp16_word(uint16_t input)
{
    const uint32_t sign = ((uint32_t)input & 0x8000U);
    const uint32_t exponent = ((uint32_t)input >> 7U) & 0xFFU;
    const uint32_t mantissa = (uint32_t)input & 0x7FU;
    int32_t fp16_exponent;

    if (exponent == 0xFFU) {
        return (uint16_t)(sign | 0x7C00U | (mantissa != 0U ? ((mantissa << 3U) | 1U) : 0U));
    }
    if (exponent == 0U) {
        return (uint16_t)sign;
    }

    fp16_exponent = (int32_t)exponent - 127 + 15;
    if (fp16_exponent >= 31) {
        return (uint16_t)(sign | 0x7C00U);
    }
    if (fp16_exponent <= 0) {
        const uint32_t significand = 0x80U | mantissa;
        const int32_t shift = 1 - fp16_exponent;
        uint32_t fp16_mantissa;

        if (shift > 10) {
            return (uint16_t)sign;
        }
        fp16_mantissa = significand << 3U;
        fp16_mantissa = (fp16_mantissa + (1U << (shift - 1))) >> shift;
        return (uint16_t)(sign | (fp16_mantissa & 0x3FFU));
    }

    return (uint16_t)(sign | ((uint32_t)fp16_exponent << 10U) | (mantissa << 3U));
}

static void bf16_to_fp16_buffer(const void *src, void *dst, uint32_t element_count)
{
    const uint16_t *input = (const uint16_t *)src;
    uint16_t *output = (uint16_t *)dst;
    uint32_t i;

    for (i = 0U; i < element_count; ++i) {
        output[i] = bf16_to_fp16_word(input[i]);
    }
}

static uint32_t fp16_to_fp32_bits(uint16_t input)
{
    const uint32_t sign = ((uint32_t)input >> 15U) & 1U;
    const uint32_t exponent = ((uint32_t)input >> 10U) & 0x1FU;
    uint32_t mantissa = (uint32_t)input & 0x3FFU;
    uint32_t exponent32;

    if (exponent == 0U) {
        if (mantissa == 0U) {
            return sign << 31U;
        }
        exponent32 = 113U;
        while ((mantissa & 0x400U) == 0U) {
            mantissa <<= 1U;
            exponent32--;
        }
        mantissa = (mantissa & 0x3FFU) << 13U;
    } else if (exponent == 0x1FU) {
        exponent32 = 0xFFU;
        mantissa <<= 13U;
    } else {
        exponent32 = exponent - 15U + 127U;
        mantissa <<= 13U;
    }
    return (sign << 31U) | (exponent32 << 23U) | mantissa;
}

static uint16_t fp16_to_bf16_word(uint16_t input)
{
    const uint32_t bits = fp16_to_fp32_bits(input);
    const uint32_t lsb = (bits >> 16U) & 1U;
    return (uint16_t)((bits + 0x7FFFU + lsb) >> 16U);
}

static void fp16_to_bf16_buffer(const void *src, void *dst, uint32_t element_count)
{
    const uint16_t *input = (const uint16_t *)src;
    uint16_t *output = (uint16_t *)dst;
    uint32_t i;

    for (i = 0U; i < element_count; ++i) {
        output[i] = fp16_to_bf16_word(input[i]);
    }
}

static fpga_buffer_t qwen_layer_hidden_buffer(fpga_runtime_t *runtime, uint32_t slot, uint32_t bytes)
{
    fpga_buffer_t buffer;
    buffer.addr = (slot == 0U) ? runtime->buffers.hidden_a.addr : runtime->buffers.hidden_b.addr;
    buffer.bytes = bytes;
    return buffer;
}

static uint32_t qwen_layer_kv_shadow_offset(
    uint32_t layer_id,
    uint32_t kv_head,
    uint32_t token_index)
{
    return (((layer_id * FPGA_QWEN_LAYER_NUM_KV_HEADS + kv_head) *
             FPGA_QWEN_LAYER_MAX_CACHE_LEN + token_index) *
            FPGA_QWEN_LAYER_HEAD_DIM * FPGA_BF16_BYTES);
}

static void qwen_layer_store_kv_shadow(
    fpga_runtime_t *runtime,
    uint32_t layer_id,
    uint32_t cache_start,
    uint32_t token_count,
    const uint8_t *k_payload,
    const uint8_t *v_payload)
{
    uint32_t head;
    uint32_t token;
    const uint32_t row_bytes = FPGA_QWEN_LAYER_HEAD_DIM * FPGA_BF16_BYTES;

    for (head = 0U; head < FPGA_QWEN_LAYER_NUM_KV_HEADS; ++head) {
        for (token = 0U; token < token_count; ++token) {
            const uint32_t src_offset = (token * FPGA_QWEN_LAYER_NUM_KV_HEADS + head) * row_bytes;
            const uint32_t dst_offset = qwen_layer_kv_shadow_offset(layer_id, head, cache_start + token);
            memcpy(
                (uint8_t *)runtime->buffers.kv_shadow_k.addr + dst_offset,
                k_payload + src_offset,
                row_bytes);
            memcpy(
                (uint8_t *)runtime->buffers.kv_shadow_v.addr + dst_offset,
                v_payload + src_offset,
                row_bytes);
        }
    }
}

static void qwen_layer_load_kv_shadow_compact(
    fpga_runtime_t *runtime,
    uint32_t layer_id,
    uint32_t cache_len,
    uint8_t *k_compact,
    uint8_t *v_compact)
{
    uint32_t head;
    const uint32_t head_bytes = cache_len * FPGA_QWEN_LAYER_HEAD_DIM * FPGA_BF16_BYTES;

    for (head = 0U; head < FPGA_QWEN_LAYER_NUM_KV_HEADS; ++head) {
        const uint32_t src_offset = qwen_layer_kv_shadow_offset(layer_id, head, 0U);
        const uint32_t dst_offset = head * head_bytes;
        memcpy(
            k_compact + dst_offset,
            (uint8_t *)runtime->buffers.kv_shadow_k.addr + src_offset,
            head_bytes);
        memcpy(
            v_compact + dst_offset,
            (uint8_t *)runtime->buffers.kv_shadow_v.addr + src_offset,
            head_bytes);
    }
}

static void qwen_layer_transpose_kv_to_head_major(
    const uint8_t *src_token_major,
    uint8_t *dst_head_major,
    uint32_t token_count)
{
    uint32_t head;
    uint32_t token;
    const uint32_t row_bytes = FPGA_QWEN_LAYER_HEAD_DIM * FPGA_BF16_BYTES;

    for (head = 0U; head < FPGA_QWEN_LAYER_NUM_KV_HEADS; ++head) {
        for (token = 0U; token < token_count; ++token) {
            const uint32_t src_offset = (token * FPGA_QWEN_LAYER_NUM_KV_HEADS + head) * row_bytes;
            const uint32_t dst_offset = (head * token_count + token) * row_bytes;
            memcpy(dst_head_major + dst_offset, src_token_major + src_offset, row_bytes);
        }
    }
}

static void qwen_layer_transpose_q_to_head_major(
    const uint8_t *src_token_major,
    uint8_t *dst_head_major,
    uint32_t token_count)
{
    uint32_t head;
    uint32_t token;
    const uint32_t row_bytes = FPGA_QWEN_LAYER_HEAD_DIM * FPGA_BF16_BYTES;

    for (head = 0U; head < KV_GQA_Q_HEADS; ++head) {
        for (token = 0U; token < token_count; ++token) {
            const uint32_t src_offset = (token * KV_GQA_Q_HEADS + head) * row_bytes;
            const uint32_t dst_offset = (head * token_count + token) * row_bytes;
            memcpy(dst_head_major + dst_offset, src_token_major + src_offset, row_bytes);
        }
    }
}

static fpga_status_t qwen_layer_run_rope_tokenwise(
    const fpga_buffer_t *q_input,
    const fpga_buffer_t *k_input,
    const fpga_buffer_t *rope_table,
    fpga_buffer_t *q_output,
    fpga_buffer_t *k_output,
    uint8_t *token_table_scratch,
    uint32_t token_count)
{
    const uint32_t q_row_bytes =
        KV_GQA_Q_HEADS * FPGA_QWEN_LAYER_HEAD_DIM * FPGA_BF16_BYTES;
    const uint32_t kv_row_bytes =
        FPGA_QWEN_LAYER_NUM_KV_HEADS * FPGA_QWEN_LAYER_HEAD_DIM * FPGA_BF16_BYTES;
    const uint32_t table_row_bytes =
        FPGA_QWEN_LAYER_HEAD_DIM * FPGA_BF16_BYTES;
    uint32_t token;

    if (q_input == 0 || k_input == 0 || rope_table == 0 ||
        q_output == 0 || k_output == 0 || token_table_scratch == 0 ||
        token_count == 0U || token_count > FPGA_QWEN_LAYER_MAX_ROWS) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    for (token = 0U; token < token_count; ++token) {
        fpga_buffer_t q_in_token;
        fpga_buffer_t k_in_token;
        fpga_buffer_t q_out_token;
        fpga_buffer_t k_out_token;
        fpga_buffer_t token_table;
        rope_params_t token_params;
        fpga_status_t status;

        memcpy(
            token_table_scratch,
            (const uint8_t *)rope_table->addr + token * table_row_bytes,
            table_row_bytes);
        memcpy(
            token_table_scratch + table_row_bytes,
            (const uint8_t *)rope_table->addr + token_count * table_row_bytes + token * table_row_bytes,
            table_row_bytes);

        q_in_token.addr = (uint8_t *)q_input->addr + token * q_row_bytes;
        q_in_token.bytes = q_row_bytes;
        k_in_token.addr = (uint8_t *)k_input->addr + token * kv_row_bytes;
        k_in_token.bytes = kv_row_bytes;
        q_out_token.addr = (uint8_t *)q_output->addr + token * q_row_bytes;
        q_out_token.bytes = q_row_bytes;
        k_out_token.addr = (uint8_t *)k_output->addr + token * kv_row_bytes;
        k_out_token.bytes = kv_row_bytes;
        token_table.addr = token_table_scratch;
        token_table.bytes = 2U * table_row_bytes;

        token_params.token_count = 1U;
        token_params.num_heads = KV_GQA_Q_HEADS;
        token_params.num_kv_heads = FPGA_QWEN_LAYER_NUM_KV_HEADS;
        token_params.head_dim = FPGA_QWEN_LAYER_HEAD_DIM;
        token_params.position_offset = 0U;

        status = op_rope_run(
            &q_in_token,
            &k_in_token,
            &token_table,
            &q_out_token,
            &k_out_token,
            &token_params);
        if (status != FPGA_STATUS_OK) {
            return status;
        }
    }
    return FPGA_STATUS_OK;
}

fpga_status_t fpga_runtime_init(fpga_runtime_t *runtime)
{
    if (runtime == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    g_swiglu_mlp_weights_valid = 0U;
    g_swiglu_mlp_cached_layer = 0U;
    g_qwen_layer_hidden_valid = 0U;
    g_qwen_layer_active_slot = 0U;
    fpga_scheduler_init(&runtime->scheduler);
    if (fpga_model_memory_map_validate() != FPGA_STATUS_OK) {
        return FPGA_STATUS_ERROR;
    }
    return fpga_buffers_init(&runtime->buffers);
}

static fpga_status_t dispatch_rmsnorm(
    fpga_runtime_t *runtime,
    uint32_t request_flags,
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
    uint32_t use_sd_weights;

    if (payload == 0 || payload_bytes < sizeof(request)) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    memcpy(&request, payload, sizeof(request));
    if (request.hidden_size != FPGA_HIDDEN_SIZE || request.row_count == 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    expected_input_bytes = request.row_count * request.hidden_size * FPGA_BF16_BYTES;
    use_sd_weights = request_uses_sd_weights(request_flags);
    if (request.input_bytes != expected_input_bytes ||
        ((!use_sd_weights && request.weight_bytes != FPGA_WEIGHT_RMS_BYTES) ||
         (use_sd_weights && request.weight_bytes != 0U))) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    expected_payload_bytes = sizeof(request) + request.input_bytes + request.weight_bytes;
    if (request.input_bytes > runtime->buffers.activation_a.bytes ||
        request.input_bytes > runtime->buffers.output.bytes ||
        (use_sd_weights == 0U && request.weight_bytes > runtime->buffers.weights.bytes) ||
        (use_sd_weights != 0U && FPGA_WEIGHT_RMS_BYTES > runtime->buffers.weights.bytes) ||
        request.input_bytes > response_payload_capacity ||
        payload_bytes != expected_payload_bytes) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    input_payload = payload + sizeof(request);
    weight_payload = input_payload + request.input_bytes;
    memcpy(runtime->buffers.activation_a.addr, input_payload, request.input_bytes);

    input_buffer.addr = runtime->buffers.activation_a.addr;
    input_buffer.bytes = request.input_bytes;
    weight_buffer.addr = runtime->buffers.weights.addr;
    weight_buffer.bytes = use_sd_weights ? FPGA_WEIGHT_RMS_BYTES : request.weight_bytes;
    output_buffer.addr = runtime->buffers.output.addr;
    output_buffer.bytes = request.input_bytes;

    if (use_sd_weights != 0U) {
        status = sd_weight_store_load_rms(
            request_layer_id(request_flags),
            request_weight_kind(request_flags),
            &weight_buffer);
        if (status != FPGA_STATUS_OK) {
            return status;
        }
    } else {
        memcpy(runtime->buffers.weights.addr, weight_payload, request.weight_bytes);
    }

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
    uint32_t request_flags,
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
    sd_weight_qkv_buffers_t sd_buffers;
    uint32_t use_sd_weights;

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
    use_sd_weights = request_uses_sd_weights(request_flags);

    if (request.x_bytes != expected_x_bytes ||
        ((!use_sd_weights &&
          (request.wq_bytes != expected_wq_bytes ||
           request.wk_bytes != expected_wkv_bytes ||
           request.wv_bytes != expected_wkv_bytes ||
           request.bq_bytes != expected_bq_bytes ||
           request.bk_bytes != expected_bkv_bytes ||
           request.bv_bytes != expected_bkv_bytes)) ||
         (use_sd_weights &&
          (request.wq_bytes != 0U ||
           request.wk_bytes != 0U ||
           request.wv_bytes != 0U ||
           request.bq_bytes != 0U ||
           request.bk_bytes != 0U ||
           request.bv_bytes != 0U))) ||
        payload_bytes != expected_payload_bytes ||
        request.x_bytes > runtime->buffers.activation_a.bytes ||
        ((!use_sd_weights && total_weight_bytes > runtime->buffers.weights.bytes) ||
         (use_sd_weights &&
          (expected_wq_bytes + expected_wkv_bytes + expected_wkv_bytes +
           expected_bq_bytes + expected_bkv_bytes + expected_bkv_bytes) >
              runtime->buffers.weights.bytes)) ||
        q_bytes > runtime->buffers.output.bytes ||
        k_bytes + v_bytes > runtime->buffers.workspace.bytes ||
        sizeof(response) + q_bytes + k_bytes + v_bytes > response_payload_capacity) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    cursor = payload + sizeof(request);
    memcpy(runtime->buffers.activation_a.addr, cursor, request.x_bytes);
    cursor += request.x_bytes;

    weight_cursor = (uint8_t *)runtime->buffers.weights.addr;
    if (use_sd_weights != 0U) {
        status = sd_weight_store_load_qkv(
            request_layer_id(request_flags),
            &runtime->buffers.weights,
            &sd_buffers);
        if (status != FPGA_STATUS_OK) {
            return status;
        }
        wq_buffer = sd_buffers.wq;
        wk_buffer = sd_buffers.wk;
        wv_buffer = sd_buffers.wv;
        bq_buffer = sd_buffers.bq;
        bk_buffer = sd_buffers.bk;
        bv_buffer = sd_buffers.bv;
    } else {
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
    }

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
    params.layer_id = 0U;
    params.cache_stride = KV_GQA_MAX_SEQ;
    params.pl_k_cache_addr = KV_GQA_PL_DDR_K_BASEADDR;
    params.pl_v_cache_addr = KV_GQA_PL_DDR_V_BASEADDR;
    params.use_pl_kv = 0U;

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
    uint32_t request_flags,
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
    uint32_t use_sd_weights;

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
    use_sd_weights = request_uses_sd_weights(request_flags);
    if (request.x_bytes != expected_x_bytes ||
        ((!use_sd_weights && request.weight_bytes != expected_weight_bytes) ||
         (use_sd_weights && request.weight_bytes != 0U)) ||
        payload_bytes != expected_payload_bytes ||
        request.x_bytes > runtime->buffers.activation_a.bytes ||
        ((!use_sd_weights && request.weight_bytes > runtime->buffers.weights.bytes) ||
         (use_sd_weights && expected_weight_bytes > runtime->buffers.weights.bytes)) ||
        request.x_bytes > runtime->buffers.output.bytes ||
        request.x_bytes > response_payload_capacity) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    weight_payload = payload + sizeof(request) + request.x_bytes;
    memcpy(runtime->buffers.activation_a.addr, payload + sizeof(request), request.x_bytes);

    x_buffer.addr = runtime->buffers.activation_a.addr;
    x_buffer.bytes = request.x_bytes;
    weight_buffer.addr = runtime->buffers.weights.addr;
    weight_buffer.bytes = use_sd_weights ? expected_weight_bytes : request.weight_bytes;
    output_buffer.addr = runtime->buffers.output.addr;
    output_buffer.bytes = request.x_bytes;
    params.row_count = request.row_count;
    params.hidden_size = request.hidden_size;

    if (use_sd_weights != 0U) {
        status = sd_weight_store_load_attention_out(
            request_layer_id(request_flags),
            &weight_buffer);
        if (status != FPGA_STATUS_OK) {
            return status;
        }
    } else {
        memcpy(runtime->buffers.weights.addr, weight_payload, request.weight_bytes);
    }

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
    uint32_t request_flags,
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
    uint32_t use_sd_weights;
    sd_weight_swiglu_buffers_t sd_buffers;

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
    use_sd_weights = request_uses_sd_weights(request_flags);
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
        use_sd_weights == 0U &&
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
    if (has_no_weights && use_sd_weights != 0U) {
        status = sd_weight_store_load_swiglu(
            request.layer_id,
            &runtime->buffers.weights,
            &sd_buffers);
        if (status != FPGA_STATUS_OK) {
            return status;
        }
        g_swiglu_mlp_cached_layer = request.layer_id;
        g_swiglu_mlp_weights_valid = 1U;
    } else if (has_full_weights) {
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
    if (has_no_weights && use_sd_weights != 0U) {
        gate_buffer = sd_buffers.gate;
        up_buffer = sd_buffers.up;
        down_buffer = sd_buffers.down;
    } else {
        gate_buffer.addr = weight_base;
        gate_buffer.bytes = SWIGLU_MLP_GATE_WEIGHT_BYTES;
        up_buffer.addr = weight_base + SWIGLU_MLP_GATE_WEIGHT_BYTES;
        up_buffer.bytes = SWIGLU_MLP_UP_WEIGHT_BYTES;
        down_buffer.addr =
            weight_base +
            SWIGLU_MLP_GATE_WEIGHT_BYTES +
            SWIGLU_MLP_UP_WEIGHT_BYTES;
        down_buffer.bytes = SWIGLU_MLP_DOWN_WEIGHT_BYTES;
    }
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

static fpga_status_t dispatch_qwen_layer_tail(
    fpga_runtime_t *runtime,
    uint32_t request_flags,
    const uint8_t *payload,
    uint32_t payload_bytes,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes,
    uint32_t *hw_time_us)
{
    qwen_layer_tail_request_payload_t request;
    qwen_layer_tail_response_payload_t response;
    const uint8_t *residual_payload;
    const uint8_t *context_payload;
    const uint8_t *post_rms_payload;
    uint8_t *swiglu_bf16_payload;
    fpga_buffer_t context_buffer;
    fpga_buffer_t residual_buffer;
    fpga_buffer_t attention_weight_buffer;
    fpga_buffer_t attention_output_buffer;
    fpga_buffer_t add_output_buffer;
    fpga_buffer_t post_rms_weight_buffer;
    fpga_buffer_t post_rms_output_buffer;
    fpga_buffer_t swiglu_input_buffer;
    fpga_buffer_t gate_buffer;
    fpga_buffer_t up_buffer;
    fpga_buffer_t down_buffer;
    fpga_buffer_t swiglu_output_buffer;
    fpga_buffer_t swiglu_bf16_buffer;
    fpga_buffer_t final_output_buffer;
    attention_out_proj_params_t attention_params;
    add_params_t add_params;
    rmsnorm_params_t rms_params;
    swiglu_mlp_params_t swiglu_params;
    sd_weight_swiglu_buffers_t swiglu_weights;
    uint32_t expected_bytes;
    uint32_t expected_payload_bytes;
    uint32_t element_count;
    uint32_t stage_mask;
    fpga_status_t status;
    fpga_runtime_tick_t hw_start;

    if (payload == 0 || payload_bytes < sizeof(request)) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    memcpy(&request, payload, sizeof(request));
    expected_bytes = request.row_count * FPGA_HIDDEN_SIZE * FPGA_BF16_BYTES;
    expected_payload_bytes =
        sizeof(request) + request.residual_bytes + request.context_bytes;
    if (request.layer_id >= SWIGLU_MLP_LAYERS ||
        request.row_count == 0U ||
        request.row_count > SWIGLU_MLP_FIXED_ROWS ||
        request.hidden_size != FPGA_HIDDEN_SIZE ||
        request.residual_bytes != expected_bytes ||
        request.context_bytes != expected_bytes ||
        request.flags != 0U ||
        payload_bytes != expected_payload_bytes ||
        request_uses_sd_weights(request_flags) == 0U ||
        request_layer_id(request_flags) != request.layer_id ||
        expected_bytes > runtime->buffers.activation_a.bytes ||
        expected_bytes > runtime->buffers.activation_b.bytes ||
        expected_bytes > runtime->buffers.output.bytes ||
        SWIGLU_MLP_FIXED_INPUT_BYTES > runtime->buffers.workspace.bytes ||
        SWIGLU_MLP_FIXED_OUTPUT_BYTES > runtime->buffers.output.bytes ||
        (SWIGLU_MLP_FIXED_INPUT_BYTES + expected_bytes) > runtime->buffers.workspace.bytes ||
        SWIGLU_MLP_ALL_WEIGHT_BYTES > runtime->buffers.weights.bytes ||
        sizeof(response) + expected_bytes > response_payload_capacity) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    residual_payload = payload + sizeof(request);
    context_payload = residual_payload + request.residual_bytes;
    memcpy(runtime->buffers.activation_a.addr, context_payload, request.context_bytes);
    memcpy(runtime->buffers.activation_b.addr, residual_payload, request.residual_bytes);

    context_buffer.addr = runtime->buffers.activation_a.addr;
    context_buffer.bytes = request.context_bytes;
    residual_buffer.addr = runtime->buffers.activation_b.addr;
    residual_buffer.bytes = request.residual_bytes;
    attention_weight_buffer.addr = runtime->buffers.weights.addr;
    attention_weight_buffer.bytes = FPGA_HIDDEN_SIZE * FPGA_HIDDEN_SIZE * FPGA_BF16_BYTES;
    attention_output_buffer.addr = runtime->buffers.output.addr;
    attention_output_buffer.bytes = expected_bytes;
    add_output_buffer.addr = runtime->buffers.activation_a.addr;
    add_output_buffer.bytes = expected_bytes;
    post_rms_weight_buffer.addr = runtime->buffers.weights.addr;
    post_rms_weight_buffer.bytes = FPGA_HIDDEN_SIZE * FPGA_BF16_BYTES;
    post_rms_output_buffer.addr = runtime->buffers.output.addr;
    post_rms_output_buffer.bytes = expected_bytes;
    swiglu_input_buffer.addr = runtime->buffers.workspace.addr;
    swiglu_input_buffer.bytes = SWIGLU_MLP_FIXED_INPUT_BYTES;
    swiglu_output_buffer.addr = runtime->buffers.output.addr;
    swiglu_output_buffer.bytes = SWIGLU_MLP_FIXED_OUTPUT_BYTES;
    swiglu_bf16_payload =
        (uint8_t *)runtime->buffers.workspace.addr + SWIGLU_MLP_FIXED_INPUT_BYTES;
    swiglu_bf16_buffer.addr = swiglu_bf16_payload;
    swiglu_bf16_buffer.bytes = expected_bytes;
    final_output_buffer.addr = runtime->buffers.activation_b.addr;
    final_output_buffer.bytes = expected_bytes;

    attention_params.row_count = request.row_count;
    attention_params.hidden_size = request.hidden_size;
    add_params.element_count = request.row_count * request.hidden_size;
    rms_params.row_count = request.row_count;
    rms_params.hidden_size = request.hidden_size;
    rms_params.eps_bits = request.eps_bits;
    swiglu_params.row_count = request.row_count;
    swiglu_params.hidden_size = request.hidden_size;
    swiglu_params.intermediate_size = SWIGLU_MLP_INTERMEDIATE_SIZE;
    element_count = request.row_count * request.hidden_size;
    stage_mask = 0U;

    runtime_hw_timer_start(&hw_start);

    status = sd_weight_store_load_attention_out(request.layer_id, &attention_weight_buffer);
    if (status != FPGA_STATUS_OK) {
        runtime_hw_timer_stop(hw_start, hw_time_us);
        return status;
    }
    status = op_attention_out_proj_run(
        &context_buffer,
        &attention_weight_buffer,
        &attention_output_buffer,
        &attention_params);
    if (status != FPGA_STATUS_OK) {
        runtime_hw_timer_stop(hw_start, hw_time_us);
        return status;
    }
    stage_mask |= QWEN_LAYER_TAIL_STAGE_ATTN_OUT;

    status = op_add_run(&residual_buffer, &attention_output_buffer, &add_output_buffer, &add_params);
    if (status != FPGA_STATUS_OK) {
        runtime_hw_timer_stop(hw_start, hw_time_us);
        return status;
    }
    stage_mask |= QWEN_LAYER_TAIL_STAGE_ATTN_ADD;

    status = sd_weight_store_load_rms(
        request.layer_id,
        FPGA_SD_WEIGHT_KIND_RMS_POST,
        &post_rms_weight_buffer);
    if (status != FPGA_STATUS_OK) {
        runtime_hw_timer_stop(hw_start, hw_time_us);
        return status;
    }
    status = op_rmsnorm_run(
        &add_output_buffer,
        &post_rms_weight_buffer,
        &post_rms_output_buffer,
        &rms_params);
    if (status != FPGA_STATUS_OK) {
        runtime_hw_timer_stop(hw_start, hw_time_us);
        return status;
    }
    stage_mask |= QWEN_LAYER_TAIL_STAGE_POST_RMS;

    post_rms_payload = (const uint8_t *)runtime->buffers.output.addr;
    bf16_to_fp16_buffer(post_rms_payload, runtime->buffers.workspace.addr, element_count);
    if (expected_bytes < SWIGLU_MLP_FIXED_INPUT_BYTES) {
        memset(
            (uint8_t *)runtime->buffers.workspace.addr + expected_bytes,
            0,
            SWIGLU_MLP_FIXED_INPUT_BYTES - expected_bytes);
    }
    status = sd_weight_store_load_swiglu(
        request.layer_id,
        &runtime->buffers.weights,
        &swiglu_weights);
    if (status != FPGA_STATUS_OK) {
        runtime_hw_timer_stop(hw_start, hw_time_us);
        return status;
    }
    gate_buffer = swiglu_weights.gate;
    up_buffer = swiglu_weights.up;
    down_buffer = swiglu_weights.down;
    status = op_swiglu_mlp_run(
        &swiglu_input_buffer,
        &gate_buffer,
        &up_buffer,
        &down_buffer,
        &swiglu_output_buffer,
        &swiglu_params);
    if (status != FPGA_STATUS_OK) {
        runtime_hw_timer_stop(hw_start, hw_time_us);
        return status;
    }
    stage_mask |= QWEN_LAYER_TAIL_STAGE_SWIGLU;

    fp32_to_bf16_buffer(runtime->buffers.output.addr, swiglu_bf16_payload, element_count);
    status = op_add_run(&add_output_buffer, &swiglu_bf16_buffer, &final_output_buffer, &add_params);
    runtime_hw_timer_stop(hw_start, hw_time_us);
    if (status != FPGA_STATUS_OK) {
        return status;
    }
    stage_mask |= QWEN_LAYER_TAIL_STAGE_MLP_ADD;

    response.layer_id = request.layer_id;
    response.row_count = request.row_count;
    response.hidden_size = request.hidden_size;
    response.output_bytes = expected_bytes;
    response.stage_mask = stage_mask;
    memcpy(response_payload, &response, sizeof(response));
    memcpy(response_payload + sizeof(response), final_output_buffer.addr, expected_bytes);
    *response_payload_bytes = sizeof(response) + expected_bytes;
    return FPGA_STATUS_OK;
}

static fpga_status_t dispatch_qwen_layer_full(
    fpga_runtime_t *runtime,
    uint32_t request_flags,
    const uint8_t *payload,
    uint32_t payload_bytes,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes,
    uint32_t *hw_time_us)
{
    qwen_layer_full_request_payload_t request;
    qwen_layer_full_response_payload_t response;
    const uint8_t *cursor;
    const uint8_t *hidden_payload;
    const uint8_t *cos_payload;
    const uint8_t *sin_payload;
    uint8_t *workspace_base;
    uint8_t *raw_k_payload;
    uint8_t *raw_v_payload;
    uint8_t *rope_k_payload;
    uint8_t *qk_q_payload;
    uint8_t *qk_k_payload;
    uint8_t *qk_v_payload;
    uint8_t *kv_update_k_payload;
    uint8_t *kv_update_v_payload;
    uint8_t *qk_weights_payload;
    uint8_t *swiglu_bf16_payload;
    uint8_t *rope_token_table_payload;
    fpga_buffer_t hidden_src_buffer;
    fpga_buffer_t hidden_dst_buffer;
    fpga_buffer_t input_rms_weight_buffer;
    fpga_buffer_t norm_output_buffer;
    fpga_buffer_t q_buffer;
    fpga_buffer_t k_buffer;
    fpga_buffer_t v_buffer;
    fpga_buffer_t rope_table_buffer;
    fpga_buffer_t rope_q_output_buffer;
    fpga_buffer_t rope_k_output_buffer;
    fpga_buffer_t kv_update_k_buffer;
    fpga_buffer_t kv_update_v_buffer;
    fpga_buffer_t kv_debug_buffer;
    fpga_buffer_t qk_q_buffer;
    fpga_buffer_t qk_k_buffer;
    fpga_buffer_t qk_v_buffer;
    fpga_buffer_t context_buffer;
    fpga_buffer_t qk_weights_buffer;
    fpga_buffer_t attention_weight_buffer;
    fpga_buffer_t attention_output_buffer;
    fpga_buffer_t attention_add_output_buffer;
    fpga_buffer_t post_rms_weight_buffer;
    fpga_buffer_t post_rms_output_buffer;
    fpga_buffer_t swiglu_input_buffer;
    fpga_buffer_t swiglu_output_buffer;
    fpga_buffer_t swiglu_bf16_buffer;
    qkv_projection_params_t qkv_params;
    kv_cache_params_t kv_params;
    qk_softmax_params_t qk_params;
    attention_out_proj_params_t attention_params;
    add_params_t add_params;
    rmsnorm_params_t rms_params;
    swiglu_mlp_params_t swiglu_params;
    sd_weight_qkv_buffers_t qkv_weights;
    sd_weight_swiglu_buffers_t swiglu_weights;
    uint32_t expected_hidden_bytes;
    uint32_t expected_q_bytes;
    uint32_t expected_kv_bytes;
    uint32_t expected_rope_table_bytes;
    uint32_t expected_payload_bytes;
    uint32_t expected_qk_kv_bytes;
    uint32_t expected_qk_weights_bytes;
    uint32_t element_count;
    uint32_t source_slot;
    uint32_t destination_slot;
    uint32_t output_bytes;
    uint32_t stage_mask;
    uint32_t use_board_rope;
    uint32_t use_pl_kv_direct;
    fpga_status_t status;
    fpga_runtime_tick_t hw_start;
    fpga_runtime_tick_t module_start;

    if (payload == 0 || payload_bytes < sizeof(request)) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    memcpy(&request, payload, sizeof(request));
    use_pl_kv_direct = (g_qwen_layer_use_pl_kv_direct != 0U) ? 1U : 0U;

    if (request.magic != QWEN_LAYER_FULL_MAGIC ||
        request.layer_id >= FPGA_QWEN_LAYER_COUNT ||
        request.row_count == 0U ||
        request.row_count > FPGA_QWEN_LAYER_MAX_ROWS ||
        request.hidden_size != FPGA_HIDDEN_SIZE ||
        request.num_heads != KV_GQA_Q_HEADS ||
        request.num_kv_heads != KV_GQA_KV_HEADS ||
        request.head_dim != KV_GQA_HEAD_DIM ||
        request.cache_len == 0U ||
        request.cache_len > QK_MAX_CACHE_LEN ||
        request.cache_start + request.row_count != request.cache_len ||
        (request.flags & ~QWEN_LAYER_FULL_ALLOWED_FLAGS) != 0U ||
        request_uses_sd_weights(request_flags) == 0U ||
        request_layer_id(request_flags) != request.layer_id) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (use_pl_kv_direct == 0U && request.cache_len > FPGA_QWEN_LAYER_MAX_CACHE_LEN) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if ((request.flags & QWEN_LAYER_FULL_FLAG_RESET_KV) != 0U && request.cache_start != 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if ((request.flags & QWEN_LAYER_FULL_FLAG_LOAD_HIDDEN) == 0U && g_qwen_layer_hidden_valid == 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    expected_hidden_bytes = request.row_count * request.hidden_size * FPGA_BF16_BYTES;
    expected_q_bytes = request.row_count * request.num_heads * request.head_dim * FPGA_BF16_BYTES;
    expected_kv_bytes = request.row_count * request.num_kv_heads * request.head_dim * FPGA_BF16_BYTES;
    expected_rope_table_bytes = request.row_count * request.head_dim * FPGA_BF16_BYTES;
    expected_qk_kv_bytes = request.num_kv_heads * request.cache_len * request.head_dim * FPGA_BF16_BYTES;
    expected_qk_weights_bytes =
        request.num_heads * request.row_count * request.cache_len * FPGA_BF16_BYTES;
    expected_payload_bytes =
        sizeof(request) +
        request.hidden_bytes +
        request.cos_bytes +
        request.sin_bytes;
    output_bytes = ((request.flags & QWEN_LAYER_FULL_FLAG_RETURN_HIDDEN) != 0U) ? expected_hidden_bytes : 0U;
    use_board_rope = (request.cos_bytes == 0U && request.sin_bytes == 0U) ? 1U : 0U;

    if (request.hidden_bytes !=
            (((request.flags & QWEN_LAYER_FULL_FLAG_LOAD_HIDDEN) != 0U) ? expected_hidden_bytes : 0U) ||
        !((request.cos_bytes == expected_rope_table_bytes &&
           request.sin_bytes == expected_rope_table_bytes) ||
          use_board_rope != 0U) ||
        payload_bytes != expected_payload_bytes ||
        expected_hidden_bytes > runtime->buffers.hidden_a.bytes ||
        expected_hidden_bytes > runtime->buffers.hidden_b.bytes ||
        expected_hidden_bytes > runtime->buffers.activation_a.bytes ||
        expected_hidden_bytes > runtime->buffers.activation_b.bytes ||
        expected_hidden_bytes > runtime->buffers.output.bytes ||
        expected_q_bytes > runtime->buffers.output.bytes ||
        (3U * expected_kv_bytes + expected_qk_weights_bytes) > runtime->buffers.workspace.bytes ||
        (2U * expected_rope_table_bytes) > runtime->buffers.activation_b.bytes ||
        (use_pl_kv_direct == 0U &&
         (expected_q_bytes + 2U * expected_qk_kv_bytes) > runtime->buffers.activation_b.bytes) ||
        SWIGLU_MLP_FIXED_INPUT_BYTES > runtime->buffers.workspace.bytes ||
        (SWIGLU_MLP_FIXED_INPUT_BYTES + expected_hidden_bytes) > runtime->buffers.workspace.bytes ||
        SWIGLU_MLP_ALL_WEIGHT_BYTES > runtime->buffers.weights.bytes ||
        sizeof(response) + output_bytes > response_payload_capacity) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    cursor = payload + sizeof(request);
    hidden_payload = cursor;
    cursor += request.hidden_bytes;
    cos_payload = cursor;
    cursor += request.cos_bytes;
    sin_payload = cursor;

    if ((request.flags & QWEN_LAYER_FULL_FLAG_LOAD_HIDDEN) != 0U) {
        g_qwen_layer_active_slot = 0U;
        memcpy(runtime->buffers.hidden_a.addr, hidden_payload, request.hidden_bytes);
        g_qwen_layer_hidden_valid = 1U;
    }

    source_slot = g_qwen_layer_active_slot;
    destination_slot = 1U - source_slot;
    hidden_src_buffer = qwen_layer_hidden_buffer(runtime, source_slot, expected_hidden_bytes);
    hidden_dst_buffer = qwen_layer_hidden_buffer(runtime, destination_slot, expected_hidden_bytes);

    workspace_base = (uint8_t *)runtime->buffers.workspace.addr;
    raw_k_payload = workspace_base;
    raw_v_payload = raw_k_payload + expected_kv_bytes;
    rope_k_payload = raw_v_payload + expected_kv_bytes;
    qk_weights_payload = rope_k_payload + expected_kv_bytes;
    rope_token_table_payload = qk_weights_payload;
    swiglu_bf16_payload = workspace_base + SWIGLU_MLP_FIXED_INPUT_BYTES;

    norm_output_buffer.addr = runtime->buffers.activation_a.addr;
    norm_output_buffer.bytes = expected_hidden_bytes;
    input_rms_weight_buffer.addr = runtime->buffers.weights.addr;
    input_rms_weight_buffer.bytes = FPGA_WEIGHT_RMS_BYTES;
    q_buffer.addr = runtime->buffers.output.addr;
    q_buffer.bytes = expected_q_bytes;
    k_buffer.addr = raw_k_payload;
    k_buffer.bytes = expected_kv_bytes;
    v_buffer.addr = raw_v_payload;
    v_buffer.bytes = expected_kv_bytes;
    rope_table_buffer.addr = runtime->buffers.activation_b.addr;
    rope_table_buffer.bytes = 2U * expected_rope_table_bytes;
    rope_q_output_buffer.addr = runtime->buffers.activation_a.addr;
    rope_q_output_buffer.bytes = expected_q_bytes;
    rope_k_output_buffer.addr = rope_k_payload;
    rope_k_output_buffer.bytes = expected_kv_bytes;
    kv_debug_buffer.addr = runtime->buffers.output.addr;
    kv_debug_buffer.bytes = runtime->buffers.output.bytes;
    qk_q_payload = (uint8_t *)runtime->buffers.activation_b.addr;
    qk_k_payload = qk_q_payload + expected_q_bytes;
    qk_v_payload = qk_k_payload + ((use_pl_kv_direct == 0U) ? expected_qk_kv_bytes : 0U);
    kv_update_k_payload = (uint8_t *)runtime->buffers.activation_b.addr;
    kv_update_v_payload = kv_update_k_payload + expected_kv_bytes;
    kv_update_k_buffer.addr = kv_update_k_payload;
    kv_update_k_buffer.bytes = expected_kv_bytes;
    kv_update_v_buffer.addr = kv_update_v_payload;
    kv_update_v_buffer.bytes = expected_kv_bytes;
    qk_q_buffer.addr = qk_q_payload;
    qk_q_buffer.bytes = expected_q_bytes;
    qk_k_buffer.addr = qk_k_payload;
    qk_k_buffer.bytes = (use_pl_kv_direct == 0U) ? expected_qk_kv_bytes : 0U;
    qk_v_buffer.addr = qk_v_payload;
    qk_v_buffer.bytes = qk_k_buffer.bytes;
    context_buffer.addr = runtime->buffers.output.addr;
    context_buffer.bytes = expected_q_bytes;
    qk_weights_buffer.addr = qk_weights_payload;
    qk_weights_buffer.bytes = expected_qk_weights_bytes;
    attention_weight_buffer.addr = runtime->buffers.weights.addr;
    attention_weight_buffer.bytes = FPGA_HIDDEN_SIZE * FPGA_HIDDEN_SIZE * FPGA_BF16_BYTES;
    attention_output_buffer.addr = runtime->buffers.activation_a.addr;
    attention_output_buffer.bytes = expected_hidden_bytes;
    attention_add_output_buffer.addr = runtime->buffers.activation_b.addr;
    attention_add_output_buffer.bytes = expected_hidden_bytes;
    post_rms_weight_buffer.addr = runtime->buffers.weights.addr;
    post_rms_weight_buffer.bytes = FPGA_WEIGHT_RMS_BYTES;
    post_rms_output_buffer.addr = runtime->buffers.output.addr;
    post_rms_output_buffer.bytes = expected_hidden_bytes;
    swiglu_input_buffer.addr = runtime->buffers.workspace.addr;
    swiglu_input_buffer.bytes = SWIGLU_MLP_FIXED_INPUT_BYTES;
    swiglu_output_buffer.addr = runtime->buffers.output.addr;
    swiglu_output_buffer.bytes = SWIGLU_MLP_FIXED_OUTPUT_BYTES;
    swiglu_bf16_buffer.addr = swiglu_bf16_payload;
    swiglu_bf16_buffer.bytes = expected_hidden_bytes;

    qkv_params.row_count = request.row_count;
    qkv_params.hidden_size = request.hidden_size;
    qkv_params.num_heads = request.num_heads;
    qkv_params.num_kv_heads = request.num_kv_heads;
    qkv_params.head_dim = request.head_dim;
    kv_params.layer_id = request.layer_id;
    kv_params.start_pos = request.cache_start;
    kv_params.token_count = request.row_count;
    kv_params.flags = ((request.flags & QWEN_LAYER_FULL_FLAG_RESET_KV) != 0U) ? KV_GQA_FLAG_RESET_SESSION : 0U;
    kv_params.cache_len = 0U;
    qk_params.query_len = request.row_count;
    qk_params.key_len = request.cache_len;
    qk_params.num_heads = request.num_heads;
    qk_params.num_kv_heads = request.num_kv_heads;
    qk_params.head_dim = request.head_dim;
    qk_params.scale_bits = 0U;
    qk_params.causal = ((request.flags & QWEN_LAYER_FULL_FLAG_CAUSAL) != 0U) ? 1U : 0U;
    qk_params.layer_id = request.layer_id;
    qk_params.cache_stride = KV_GQA_MAX_SEQ;
    qk_params.pl_k_cache_addr = KV_GQA_PL_DDR_K_BASEADDR;
    qk_params.pl_v_cache_addr = KV_GQA_PL_DDR_V_BASEADDR;
    qk_params.use_pl_kv = use_pl_kv_direct;
    attention_params.row_count = request.row_count;
    attention_params.hidden_size = request.hidden_size;
    add_params.element_count = request.row_count * request.hidden_size;
    rms_params.row_count = request.row_count;
    rms_params.hidden_size = request.hidden_size;
    rms_params.eps_bits = request.eps_bits;
    swiglu_params.row_count = request.row_count;
    swiglu_params.hidden_size = request.hidden_size;
    swiglu_params.intermediate_size = SWIGLU_MLP_INTERMEDIATE_SIZE;
    element_count = request.row_count * request.hidden_size;
    stage_mask = 0U;

    runtime_hw_timer_start(&hw_start);

    runtime_hw_timer_start(&module_start);
    status = sd_weight_store_load_rms(
        request.layer_id,
        FPGA_SD_WEIGHT_KIND_RMS_INPUT,
        &input_rms_weight_buffer);
    runtime_record_elapsed(runtime, FPGA_SCHED_PERF_INPUT_RMS_WEIGHT_LOAD, module_start);
    if (status != FPGA_STATUS_OK) {
        runtime_hw_timer_stop(hw_start, hw_time_us);
        return status;
    }
    runtime_hw_timer_start(&module_start);
    status = op_rmsnorm_run(
        &hidden_src_buffer,
        &input_rms_weight_buffer,
        &norm_output_buffer,
        &rms_params);
    runtime_record_elapsed(runtime, FPGA_SCHED_PERF_INPUT_RMS, module_start);
    if (status != FPGA_STATUS_OK) {
        runtime_hw_timer_stop(hw_start, hw_time_us);
        return status;
    }
    stage_mask |= QWEN_LAYER_FULL_STAGE_INPUT_RMS;

    runtime_hw_timer_start(&module_start);
    status = sd_weight_store_load_qkv(request.layer_id, &runtime->buffers.weights, &qkv_weights);
    runtime_record_elapsed(runtime, FPGA_SCHED_PERF_QKV_WEIGHT_LOAD, module_start);
    if (status != FPGA_STATUS_OK) {
        runtime_hw_timer_stop(hw_start, hw_time_us);
        return status;
    }
    runtime_hw_timer_start(&module_start);
    status = op_qkv_projection_run(
        &norm_output_buffer,
        &qkv_weights.wq,
        &qkv_weights.wk,
        &qkv_weights.wv,
        &qkv_weights.bq,
        &qkv_weights.bk,
        &qkv_weights.bv,
        &q_buffer,
        &k_buffer,
        &v_buffer,
        &qkv_params);
    runtime_record_elapsed(runtime, FPGA_SCHED_PERF_QKV_PROJECTION, module_start);
    if (status != FPGA_STATUS_OK) {
        runtime_hw_timer_stop(hw_start, hw_time_us);
        return status;
    }
    stage_mask |= QWEN_LAYER_FULL_STAGE_QKV;

    runtime_hw_timer_start(&module_start);
    if (use_board_rope != 0U) {
        status = sd_weight_store_get_rope_slice(
            request.cache_start,
            request.row_count,
            &rope_table_buffer);
        if (status != FPGA_STATUS_OK) {
            runtime_hw_timer_stop(hw_start, hw_time_us);
            return status;
        }
    } else {
        memcpy(rope_table_buffer.addr, cos_payload, expected_rope_table_bytes);
        memcpy(
            (uint8_t *)rope_table_buffer.addr + expected_rope_table_bytes,
            sin_payload,
            expected_rope_table_bytes);
        fpga_flush_buffer(&rope_table_buffer);
    }
    runtime_record_elapsed(runtime, FPGA_SCHED_PERF_ROPE_TABLE_LOAD, module_start);
    runtime_hw_timer_start(&module_start);
    status = qwen_layer_run_rope_tokenwise(
        &q_buffer,
        &k_buffer,
        &rope_table_buffer,
        &rope_q_output_buffer,
        &rope_k_output_buffer,
        rope_token_table_payload,
        request.row_count);
    runtime_record_elapsed(runtime, FPGA_SCHED_PERF_ROPE, module_start);
    if (status != FPGA_STATUS_OK) {
        runtime_hw_timer_stop(hw_start, hw_time_us);
        return status;
    }
    stage_mask |= QWEN_LAYER_FULL_STAGE_ROPE;

    if (request.cache_start + request.row_count <= FPGA_QWEN_LAYER_MAX_CACHE_LEN) {
        runtime_hw_timer_start(&module_start);
        qwen_layer_store_kv_shadow(
            runtime,
            request.layer_id,
            request.cache_start,
            request.row_count,
            (const uint8_t *)rope_k_output_buffer.addr,
            (const uint8_t *)v_buffer.addr);
        runtime_record_elapsed(runtime, FPGA_SCHED_PERF_KV_SHADOW_STORE, module_start);
    }
    runtime_hw_timer_start(&module_start);
    qwen_layer_transpose_kv_to_head_major(
        (const uint8_t *)rope_k_output_buffer.addr,
        kv_update_k_payload,
        request.row_count);
    qwen_layer_transpose_kv_to_head_major(
        (const uint8_t *)v_buffer.addr,
        kv_update_v_payload,
        request.row_count);
    runtime_record_elapsed(runtime, FPGA_SCHED_PERF_KV_TRANSPOSE_UPDATE, module_start);
    runtime_hw_timer_start(&module_start);
    status = op_kv_cache_update_run(
        &kv_update_k_buffer,
        &kv_update_v_buffer,
        &kv_debug_buffer,
        &kv_debug_buffer,
        &kv_params);
    runtime_record_elapsed(runtime, FPGA_SCHED_PERF_KV_CACHE_UPDATE, module_start);
    if (status != FPGA_STATUS_OK) {
        runtime_hw_timer_stop(hw_start, hw_time_us);
        return status;
    }
    stage_mask |= QWEN_LAYER_FULL_STAGE_KV_CACHE;

    runtime_hw_timer_start(&module_start);
    qwen_layer_transpose_q_to_head_major(
        (const uint8_t *)rope_q_output_buffer.addr,
        qk_q_payload,
        request.row_count);
    runtime_record_elapsed(runtime, FPGA_SCHED_PERF_Q_TRANSPOSE, module_start);
    if (use_pl_kv_direct == 0U) {
        runtime_hw_timer_start(&module_start);
        qwen_layer_load_kv_shadow_compact(
            runtime,
            request.layer_id,
            request.cache_len,
            qk_k_payload,
            qk_v_payload);
        runtime_record_elapsed(runtime, FPGA_SCHED_PERF_KV_SHADOW_COMPACT_LOAD, module_start);
    }
    runtime_hw_timer_start(&module_start);
    status = op_qk_softmax_attention_run(
        &qk_q_buffer,
        &qk_k_buffer,
        &qk_v_buffer,
        &context_buffer,
        &qk_weights_buffer,
        &qk_params);
    runtime_record_elapsed(runtime, FPGA_SCHED_PERF_QK_SOFTMAX_ATTENTION, module_start);
    if (status != FPGA_STATUS_OK) {
        runtime_hw_timer_stop(hw_start, hw_time_us);
        return status;
    }
    stage_mask |= QWEN_LAYER_FULL_STAGE_QK;

    runtime_hw_timer_start(&module_start);
    status = sd_weight_store_load_attention_out(request.layer_id, &attention_weight_buffer);
    runtime_record_elapsed(runtime, FPGA_SCHED_PERF_ATTN_OUT_WEIGHT_LOAD, module_start);
    if (status != FPGA_STATUS_OK) {
        runtime_hw_timer_stop(hw_start, hw_time_us);
        return status;
    }
    runtime_hw_timer_start(&module_start);
    status = op_attention_out_proj_run(
        &context_buffer,
        &attention_weight_buffer,
        &attention_output_buffer,
        &attention_params);
    runtime_record_elapsed(runtime, FPGA_SCHED_PERF_ATTN_OUT_PROJ, module_start);
    if (status != FPGA_STATUS_OK) {
        runtime_hw_timer_stop(hw_start, hw_time_us);
        return status;
    }
    stage_mask |= QWEN_LAYER_FULL_STAGE_ATTN_OUT;

    runtime_hw_timer_start(&module_start);
    status = op_add_run(
        &hidden_src_buffer,
        &attention_output_buffer,
        &attention_add_output_buffer,
        &add_params);
    runtime_record_elapsed(runtime, FPGA_SCHED_PERF_ATTN_RESIDUAL_ADD, module_start);
    if (status != FPGA_STATUS_OK) {
        runtime_hw_timer_stop(hw_start, hw_time_us);
        return status;
    }
    stage_mask |= QWEN_LAYER_FULL_STAGE_ATTN_ADD;

    runtime_hw_timer_start(&module_start);
    status = sd_weight_store_load_rms(
        request.layer_id,
        FPGA_SD_WEIGHT_KIND_RMS_POST,
        &post_rms_weight_buffer);
    runtime_record_elapsed(runtime, FPGA_SCHED_PERF_POST_RMS_WEIGHT_LOAD, module_start);
    if (status != FPGA_STATUS_OK) {
        runtime_hw_timer_stop(hw_start, hw_time_us);
        return status;
    }
    runtime_hw_timer_start(&module_start);
    status = op_rmsnorm_run(
        &attention_add_output_buffer,
        &post_rms_weight_buffer,
        &post_rms_output_buffer,
        &rms_params);
    runtime_record_elapsed(runtime, FPGA_SCHED_PERF_POST_RMS, module_start);
    if (status != FPGA_STATUS_OK) {
        runtime_hw_timer_stop(hw_start, hw_time_us);
        return status;
    }
    stage_mask |= QWEN_LAYER_FULL_STAGE_POST_RMS;

    runtime_hw_timer_start(&module_start);
    bf16_to_fp16_buffer(post_rms_output_buffer.addr, swiglu_input_buffer.addr, element_count);
    if (expected_hidden_bytes < SWIGLU_MLP_FIXED_INPUT_BYTES) {
        memset(
            (uint8_t *)swiglu_input_buffer.addr + expected_hidden_bytes,
            0,
            SWIGLU_MLP_FIXED_INPUT_BYTES - expected_hidden_bytes);
    }
    runtime_record_elapsed(runtime, FPGA_SCHED_PERF_SWIGLU_BF16_TO_FP16, module_start);
    runtime_hw_timer_start(&module_start);
    status = sd_weight_store_load_swiglu(
        request.layer_id,
        &runtime->buffers.weights,
        &swiglu_weights);
    runtime_record_elapsed(runtime, FPGA_SCHED_PERF_SWIGLU_WEIGHT_LOAD, module_start);
    if (status != FPGA_STATUS_OK) {
        runtime_hw_timer_stop(hw_start, hw_time_us);
        return status;
    }
    runtime_hw_timer_start(&module_start);
    status = op_swiglu_mlp_run(
        &swiglu_input_buffer,
        &swiglu_weights.gate,
        &swiglu_weights.up,
        &swiglu_weights.down,
        &swiglu_output_buffer,
        &swiglu_params);
    runtime_record_elapsed(runtime, FPGA_SCHED_PERF_SWIGLU_MLP, module_start);
    if (status != FPGA_STATUS_OK) {
        runtime_hw_timer_stop(hw_start, hw_time_us);
        return status;
    }
    stage_mask |= QWEN_LAYER_FULL_STAGE_SWIGLU;

    runtime_hw_timer_start(&module_start);
    fp32_to_bf16_buffer(swiglu_output_buffer.addr, swiglu_bf16_payload, element_count);
    runtime_record_elapsed(runtime, FPGA_SCHED_PERF_SWIGLU_FP32_TO_BF16, module_start);
    runtime_hw_timer_start(&module_start);
    status = op_add_run(
        &attention_add_output_buffer,
        &swiglu_bf16_buffer,
        &hidden_dst_buffer,
        &add_params);
    runtime_record_elapsed(runtime, FPGA_SCHED_PERF_MLP_RESIDUAL_ADD, module_start);
    runtime_hw_timer_stop(hw_start, hw_time_us);
    if (status != FPGA_STATUS_OK) {
        return status;
    }
    stage_mask |= QWEN_LAYER_FULL_STAGE_MLP_ADD;

    g_qwen_layer_active_slot = destination_slot;
    g_qwen_layer_hidden_valid = 1U;
    g_qwen_layer_active_rows = request.row_count;

    response.magic = QWEN_LAYER_FULL_MAGIC;
    response.layer_id = request.layer_id;
    response.row_count = request.row_count;
    response.hidden_size = request.hidden_size;
    response.cache_len = request.cache_len;
    response.output_bytes = output_bytes;
    response.stage_mask = stage_mask;
    response.active_slot = g_qwen_layer_active_slot;
    memcpy(response_payload, &response, sizeof(response));
    *response_payload_bytes = sizeof(response);
    if (output_bytes != 0U) {
        memcpy(response_payload + *response_payload_bytes, hidden_dst_buffer.addr, output_bytes);
        *response_payload_bytes += output_bytes;
    }
    return FPGA_STATUS_OK;
}

#define QWEN_DEFAULT_EPS_BITS 0x358637BDU

void fpga_runtime_reset_qwen_layer_state(fpga_runtime_t *runtime)
{
    (void)runtime;
    g_qwen_layer_hidden_valid = 0U;
    g_qwen_layer_active_slot = 0U;
    g_qwen_layer_active_rows = 0U;
    g_qwen_layer_use_pl_kv_direct =
        (FPGA_QK_ATTENTION_USE_PL_KV_DIRECT != 0U) ? 1U : 0U;
}

void fpga_runtime_set_qwen_layer_pl_kv_direct(fpga_runtime_t *runtime, uint32_t enable)
{
    (void)runtime;
    g_qwen_layer_use_pl_kv_direct = (enable != 0U) ? 1U : 0U;
}

fpga_status_t fpga_runtime_run_embedding_local(
    fpga_runtime_t *runtime,
    uint32_t token_id,
    uint32_t *hw_time_us)
{
    return fpga_runtime_run_embedding_block_local(runtime, &token_id, 1U, hw_time_us);
}

fpga_status_t fpga_runtime_run_embedding_block_local(
    fpga_runtime_t *runtime,
    const uint32_t *token_ids,
    uint32_t token_count,
    uint32_t *hw_time_us)
{
    embedding_params_t params;
    fpga_buffer_t token_buffer;
    fpga_buffer_t output_buffer;
    fpga_runtime_tick_t hw_start;
    fpga_runtime_tick_t module_start;
    fpga_status_t status;
    uint32_t token_bytes;
    uint32_t output_bytes;
    uint32_t element_count;
    uint32_t i;

    if (runtime == 0 || token_ids == 0 ||
        token_count == 0U || token_count > EMBEDDING_MAX_TOKENS ||
        runtime->buffers.workspace.addr == 0 || runtime->buffers.output.addr == 0 ||
        runtime->buffers.hidden_a.addr == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    token_bytes = token_count * EMBEDDING_TOKEN_ID_BYTES;
    element_count = token_count * EMBEDDING_HIDDEN_SIZE;
    output_bytes = element_count * EMBEDDING_ELEMENT_BYTES;
    if (token_bytes > runtime->buffers.workspace.bytes ||
        output_bytes > runtime->buffers.output.bytes ||
        output_bytes > runtime->buffers.hidden_a.bytes) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    for (i = 0U; i < token_count; ++i) {
        if (token_ids[i] >= EMBEDDING_VOCAB_SIZE) {
            return FPGA_STATUS_BAD_REQUEST;
        }
    }

    memcpy(runtime->buffers.workspace.addr, token_ids, token_bytes);
    token_buffer.addr = runtime->buffers.workspace.addr;
    token_buffer.bytes = token_bytes;
    output_buffer.addr = runtime->buffers.output.addr;
    output_buffer.bytes = output_bytes;
    params.token_count = token_count;
    params.hidden_size = EMBEDDING_HIDDEN_SIZE;
    params.vocab_size = EMBEDDING_VOCAB_SIZE;
    params.output_bytes = 0U;
    params.status = EMBEDDING_STATUS_ERROR;

    runtime_hw_timer_start(&hw_start);
    runtime_hw_timer_start(&module_start);
    status = op_embedding_run(&token_buffer, &output_buffer, &params);
    if (status == FPGA_STATUS_OK && params.status != EMBEDDING_STATUS_OK) {
        status = FPGA_STATUS_ERROR;
    }
    if (status == FPGA_STATUS_OK && params.output_bytes == output_bytes) {
        fp16_to_bf16_buffer(
            output_buffer.addr,
            runtime->buffers.hidden_a.addr,
            element_count);
    } else if (status == FPGA_STATUS_OK) {
        status = FPGA_STATUS_ERROR;
    }
    runtime_record_elapsed(runtime, FPGA_SCHED_PERF_EMBEDDING, module_start);
    runtime_hw_timer_stop(hw_start, hw_time_us);
    return status;
}

fpga_status_t fpga_runtime_run_qwen_layer_local(
    fpga_runtime_t *runtime,
    uint32_t layer_id,
    uint32_t cache_start,
    uint32_t cache_len,
    uint32_t reset_kv,
    uint32_t *hw_time_us)
{
    return fpga_runtime_run_qwen_layer_block_local(
        runtime,
        layer_id,
        1U,
        cache_start,
        cache_len,
        reset_kv,
        0U,
        hw_time_us);
}

fpga_status_t fpga_runtime_run_qwen_layer_block_local(
    fpga_runtime_t *runtime,
    uint32_t layer_id,
    uint32_t row_count,
    uint32_t cache_start,
    uint32_t cache_len,
    uint32_t reset_kv,
    uint32_t causal,
    uint32_t *hw_time_us)
{
    qwen_layer_full_request_payload_t request;
    fpga_request_header_t outer_request;
    uint32_t response_payload_bytes = 0U;
    uint32_t request_flags;
    uint32_t hidden_bytes;

    if (runtime == 0 || layer_id >= FPGA_QWEN_LAYER_COUNT ||
        row_count == 0U || row_count > FPGA_QWEN_LAYER_MAX_ROWS ||
        cache_len == 0U || cache_len > QK_MAX_CACHE_LEN ||
        cache_start + row_count != cache_len || runtime->buffers.workspace.addr == 0 ||
        runtime->buffers.hidden_a.addr == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    hidden_bytes = row_count * FPGA_HIDDEN_SIZE * FPGA_BF16_BYTES;
    if (hidden_bytes > runtime->buffers.hidden_a.bytes ||
        sizeof(request) + hidden_bytes > runtime->buffers.workspace.bytes) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    memset(&request, 0, sizeof(request));
    request.magic = QWEN_LAYER_FULL_MAGIC;
    request.layer_id = layer_id;
    request.row_count = row_count;
    request.hidden_size = FPGA_HIDDEN_SIZE;
    request.num_heads = KV_GQA_Q_HEADS;
    request.num_kv_heads = KV_GQA_KV_HEADS;
    request.head_dim = KV_GQA_HEAD_DIM;
    request.cache_start = cache_start;
    request.cache_len = cache_len;
    request.eps_bits = QWEN_DEFAULT_EPS_BITS;
    request.flags = (layer_id == 0U) ? QWEN_LAYER_FULL_FLAG_LOAD_HIDDEN : 0U;
    if (reset_kv != 0U) {
        request.flags |= QWEN_LAYER_FULL_FLAG_RESET_KV;
    }
    if (causal != 0U) {
        request.flags |= QWEN_LAYER_FULL_FLAG_CAUSAL;
    }
    request.hidden_bytes = (request.flags & QWEN_LAYER_FULL_FLAG_LOAD_HIDDEN) != 0U ?
        hidden_bytes : 0U;

    memcpy(runtime->buffers.workspace.addr, &request, sizeof(request));
    if (request.hidden_bytes != 0U) {
        memcpy(
            (uint8_t *)runtime->buffers.workspace.addr + sizeof(request),
            runtime->buffers.hidden_a.addr,
            request.hidden_bytes);
    }

    request_flags = FPGA_REQ_FLAG_USE_SD_WEIGHTS |
        ((layer_id << FPGA_REQ_FLAG_LAYER_SHIFT) & FPGA_REQ_FLAG_LAYER_MASK);
    memset(&outer_request, 0, sizeof(outer_request));
    outer_request.opcode = FPGA_OP_RUN_QWEN_FULL_LAYER;
    outer_request.flags = request_flags;
    outer_request.payload_bytes = sizeof(request) + request.hidden_bytes;

    return dispatch_qwen_layer_full(
        runtime,
        request_flags,
        (const uint8_t *)runtime->buffers.workspace.addr,
        outer_request.payload_bytes,
        (uint8_t *)runtime->buffers.workspace.addr,
        (uint32_t)runtime->buffers.workspace.bytes,
        &response_payload_bytes,
        hw_time_us);
}

fpga_status_t fpga_runtime_run_final_head_local(
    fpga_runtime_t *runtime,
    uint32_t *selected_token,
    uint32_t *hw_time_us)
{
    const uint32_t hidden_row_bytes = FPGA_HIDDEN_SIZE * FPGA_BF16_BYTES;
    fpga_buffer_t hidden_bf16;
    fpga_buffer_t final_rms_weight;
    fpga_buffer_t norm_output;
    fpga_buffer_t hidden_fp16;
    fpga_buffer_t history;
    fpga_buffer_t logits;
    rmsnorm_params_t rms_params;
    lm_head_params_t lm_params;
    fpga_runtime_tick_t hw_start;
    fpga_runtime_tick_t module_start;
    fpga_status_t status;

    if (runtime == 0 || selected_token == 0 ||
        g_qwen_layer_hidden_valid == 0U || g_qwen_layer_active_rows == 0U) {
        return FPGA_STATUS_STATE_MISMATCH;
    }

    hidden_bf16 = qwen_layer_hidden_buffer(runtime, g_qwen_layer_active_slot,
                                           g_qwen_layer_active_rows * hidden_row_bytes);
    hidden_bf16.addr =
        (uint8_t *)hidden_bf16.addr + (g_qwen_layer_active_rows - 1U) * hidden_row_bytes;
    hidden_bf16.bytes = hidden_row_bytes;
    final_rms_weight.addr = 0;
    final_rms_weight.bytes = 0U;
    norm_output.addr = runtime->buffers.activation_a.addr;
    norm_output.bytes = FPGA_HIDDEN_SIZE * FPGA_BF16_BYTES;
    hidden_fp16.addr = runtime->buffers.output.addr;
    hidden_fp16.bytes = LM_HEAD_HIDDEN_BYTES;
    history.addr = runtime->buffers.workspace.addr;
    history.bytes = 0U;
    logits.addr = runtime->buffers.activation_b.addr;
    logits.bytes = runtime->buffers.activation_b.bytes;

    rms_params.row_count = 1U;
    rms_params.hidden_size = FPGA_HIDDEN_SIZE;
    rms_params.eps_bits = QWEN_DEFAULT_EPS_BITS;
    memset(&lm_params, 0, sizeof(lm_params));
    lm_params.flags = 0U;
    lm_params.hidden_size = LM_HEAD_HIDDEN_SIZE;
    lm_params.vocab_size = LM_HEAD_VOCAB_SIZE;
    lm_params.history_words = 0U;
    lm_params.status = LM_HEAD_STATUS_ERROR;

    runtime_hw_timer_start(&hw_start);
    runtime_hw_timer_start(&module_start);
    status = sd_weight_store_load_rms(0U, FPGA_SD_WEIGHT_KIND_RMS_FINAL, &final_rms_weight);
    runtime_record_elapsed(runtime, FPGA_SCHED_PERF_FINAL_RMS_WEIGHT_LOAD, module_start);
    if (status == FPGA_STATUS_OK) {
        runtime_hw_timer_start(&module_start);
        status = op_rmsnorm_run(&hidden_bf16, &final_rms_weight, &norm_output, &rms_params);
        runtime_record_elapsed(runtime, FPGA_SCHED_PERF_FINAL_RMS, module_start);
    }
    if (status == FPGA_STATUS_OK) {
        runtime_hw_timer_start(&module_start);
        bf16_to_fp16_buffer(norm_output.addr, hidden_fp16.addr, FPGA_HIDDEN_SIZE);
        runtime_record_elapsed(runtime, FPGA_SCHED_PERF_FINAL_BF16_TO_FP16, module_start);
        runtime_hw_timer_start(&module_start);
        status = op_lm_head_run(&hidden_fp16, &history, &logits, &lm_params);
        runtime_record_elapsed(runtime, FPGA_SCHED_PERF_LM_HEAD, module_start);
    }
    runtime_hw_timer_stop(hw_start, hw_time_us);
    if (status != FPGA_STATUS_OK) {
        return status;
    }
    if (lm_params.status != LM_HEAD_STATUS_OK) {
        return FPGA_STATUS_ERROR;
    }
    *selected_token = lm_params.selected_token;
    return FPGA_STATUS_OK;
}

static fpga_status_t dispatch_sd_weight_status(
    const uint8_t *payload,
    uint32_t payload_bytes,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes)
{
    (void)payload;
    if (payload_bytes != 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    return sd_weight_store_status_json(
        (char *)response_payload,
        response_payload_capacity,
        response_payload_bytes);
}

static fpga_status_t dispatch_sd_weight_load_shared(
    fpga_runtime_t *runtime,
    const uint8_t *payload,
    uint32_t payload_bytes,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes)
{
    fpga_status_t status;

    (void)payload;
    if (payload_bytes != 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    status = sd_weight_store_load_shared(&runtime->buffers.workspace);
    (void)sd_weight_store_status_json(
        (char *)response_payload,
        response_payload_capacity,
        response_payload_bytes);
    return status;
}

static fpga_status_t dispatch_sd_weight_probe_shared(
    const uint8_t *payload,
    uint32_t payload_bytes,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes)
{
    fpga_status_t status;

    (void)payload;
    if (payload_bytes != 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    status = sd_weight_store_probe_shared();
    (void)sd_weight_store_status_json(
        (char *)response_payload,
        response_payload_capacity,
        response_payload_bytes);
    return status;
}

static fpga_status_t dispatch_sd_weight_shared_chunk(
    fpga_runtime_t *runtime,
    const uint8_t *payload,
    uint32_t payload_bytes,
    uint32_t write_lm_head,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes)
{
    fpga_status_t status;
    uint32_t offset;
    uint32_t bytes;
    uint32_t reserved;

    if (payload == 0 || payload_bytes != 12U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    memcpy(&offset, &payload[0], sizeof(offset));
    memcpy(&bytes, &payload[4], sizeof(bytes));
    memcpy(&reserved, &payload[8], sizeof(reserved));
    if (reserved != 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    status = sd_weight_store_read_shared_chunk(
        &runtime->buffers.workspace,
        offset,
        bytes,
        write_lm_head);
    (void)sd_weight_store_status_json(
        (char *)response_payload,
        response_payload_capacity,
        response_payload_bytes);
    return status;
}

static fpga_status_t dispatch_sd_weight_preload_all(
    fpga_runtime_t *runtime,
    const uint8_t *payload,
    uint32_t payload_bytes,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes)
{
    fpga_status_t status;

    (void)payload;
    if (payload_bytes != 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    status = sd_weight_store_preload_all(&runtime->buffers.workspace);
    (void)sd_weight_store_status_json(
        (char *)response_payload,
        response_payload_capacity,
        response_payload_bytes);
    return status;
}

static fpga_status_t dispatch_sd_weight_preload_layer(
    fpga_runtime_t *runtime,
    const uint8_t *payload,
    uint32_t payload_bytes,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes)
{
    fpga_status_t status;
    uint32_t layer_id;

    if (payload == 0 || payload_bytes != sizeof(uint32_t)) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    memcpy(&layer_id, payload, sizeof(layer_id));
    status = sd_weight_store_preload_layer(layer_id, &runtime->buffers.workspace);
    (void)sd_weight_store_status_json(
        (char *)response_payload,
        response_payload_capacity,
        response_payload_bytes);
    return status;
}

static fpga_status_t dispatch_sd_weight_preload_final(
    fpga_runtime_t *runtime,
    const uint8_t *payload,
    uint32_t payload_bytes,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes)
{
    fpga_status_t status;

    (void)payload;
    if (payload_bytes != 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    status = sd_weight_store_preload_final(&runtime->buffers.workspace);
    (void)sd_weight_store_status_json(
        (char *)response_payload,
        response_payload_capacity,
        response_payload_bytes);
    return status;
}

static fpga_status_t dispatch_sd_weight_preload_rope(
    fpga_runtime_t *runtime,
    const uint8_t *payload,
    uint32_t payload_bytes,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes)
{
    fpga_status_t status;

    (void)payload;
    if (payload_bytes != 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    status = sd_weight_store_preload_rope(&runtime->buffers.workspace);
    (void)sd_weight_store_status_json(
        (char *)response_payload,
        response_payload_capacity,
        response_payload_bytes);
    return status;
}

static fpga_status_t dispatch_sd_weight_clear_cache(
    const uint8_t *payload,
    uint32_t payload_bytes,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes)
{
    fpga_status_t status;

    (void)payload;
    if (payload_bytes != 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    status = sd_weight_store_clear_cache();
    (void)sd_weight_store_status_json(
        (char *)response_payload,
        response_payload_capacity,
        response_payload_bytes);
    return status;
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
            request->flags,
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
            request->flags,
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
            request->flags,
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
            request->flags,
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
    case FPGA_OP_RUN_QWEN_FULL_LAYER:
        return dispatch_qwen_layer_full(
            runtime,
            request->flags,
            payload,
            request->payload_bytes,
            response_payload,
            response_payload_capacity,
            response_payload_bytes,
            hw_time_us);
    case FPGA_OP_RUN_QWEN_LAYER:
        if (request->payload_bytes >= sizeof(uint32_t)) {
            uint32_t layer_magic;
            memcpy(&layer_magic, payload, sizeof(layer_magic));
            if (layer_magic == QWEN_LAYER_FULL_MAGIC) {
                return dispatch_qwen_layer_full(
                    runtime,
                    request->flags,
                    payload,
                    request->payload_bytes,
                    response_payload,
                    response_payload_capacity,
                    response_payload_bytes,
                    hw_time_us);
            }
        }
        return dispatch_qwen_layer_tail(
            runtime,
            request->flags,
            payload,
            request->payload_bytes,
            response_payload,
            response_payload_capacity,
            response_payload_bytes,
            hw_time_us);
    case FPGA_OP_SD_WEIGHT_STATUS:
        return dispatch_sd_weight_status(
            payload,
            request->payload_bytes,
            response_payload,
            response_payload_capacity,
            response_payload_bytes);
    case FPGA_OP_SD_WEIGHT_LOAD_SHARED:
        return dispatch_sd_weight_load_shared(
            runtime,
            payload,
            request->payload_bytes,
            response_payload,
            response_payload_capacity,
            response_payload_bytes);
    case FPGA_OP_SD_WEIGHT_PROBE_SHARED:
        return dispatch_sd_weight_probe_shared(
            payload,
            request->payload_bytes,
            response_payload,
            response_payload_capacity,
            response_payload_bytes);
    case FPGA_OP_SD_WEIGHT_READ_SHARED_CHUNK:
        return dispatch_sd_weight_shared_chunk(
            runtime,
            payload,
            request->payload_bytes,
            0U,
            response_payload,
            response_payload_capacity,
            response_payload_bytes);
    case FPGA_OP_SD_WEIGHT_LOAD_SHARED_CHUNK:
        return dispatch_sd_weight_shared_chunk(
            runtime,
            payload,
            request->payload_bytes,
            1U,
            response_payload,
            response_payload_capacity,
            response_payload_bytes);
    case FPGA_OP_SD_WEIGHT_PRELOAD_ALL:
        return dispatch_sd_weight_preload_all(
            runtime,
            payload,
            request->payload_bytes,
            response_payload,
            response_payload_capacity,
            response_payload_bytes);
    case FPGA_OP_SD_WEIGHT_PRELOAD_LAYER:
        return dispatch_sd_weight_preload_layer(
            runtime,
            payload,
            request->payload_bytes,
            response_payload,
            response_payload_capacity,
            response_payload_bytes);
    case FPGA_OP_SD_WEIGHT_PRELOAD_FINAL:
        return dispatch_sd_weight_preload_final(
            runtime,
            payload,
            request->payload_bytes,
            response_payload,
            response_payload_capacity,
            response_payload_bytes);
    case FPGA_OP_SD_WEIGHT_PRELOAD_ROPE:
        return dispatch_sd_weight_preload_rope(
            runtime,
            payload,
            request->payload_bytes,
            response_payload,
            response_payload_capacity,
            response_payload_bytes);
    case FPGA_OP_SD_WEIGHT_CLEAR_CACHE:
        return dispatch_sd_weight_clear_cache(
            payload,
            request->payload_bytes,
            response_payload,
            response_payload_capacity,
            response_payload_bytes);
    default:
        return FPGA_STATUS_UNSUPPORTED;
    }
}
