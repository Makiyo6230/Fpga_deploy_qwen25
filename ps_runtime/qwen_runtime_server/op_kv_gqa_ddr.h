#ifndef OP_KV_GQA_DDR_H_
#define OP_KV_GQA_DDR_H_

#include <stdint.h>

#define KV_GQA_LAYERS 24U
#define KV_GQA_Q_HEADS 14U
#define KV_GQA_KV_HEADS 2U
#define KV_GQA_HEAD_DIM 64U
#define KV_GQA_MAX_SEQ 2048U
#define KV_GQA_MAX_UPDATE_TOKENS 64U
#define KV_GQA_ELEMENT_BYTES 2U

#define KV_GQA_FLAG_RESET_SESSION 1U
#define KV_GQA_FLAG_DEBUG_REPEAT 2U

#define KV_GQA_INPUT_WORDS (KV_GQA_KV_HEADS * KV_GQA_MAX_UPDATE_TOKENS * KV_GQA_HEAD_DIM)
#define KV_GQA_DEBUG_WORDS (KV_GQA_Q_HEADS * KV_GQA_MAX_UPDATE_TOKENS * KV_GQA_HEAD_DIM)
#define KV_GQA_MAX_INPUT_BYTES (KV_GQA_INPUT_WORDS * KV_GQA_ELEMENT_BYTES)
#define KV_GQA_MAX_DEBUG_BYTES (2U * KV_GQA_DEBUG_WORDS * KV_GQA_ELEMENT_BYTES)

#ifndef KV_GQA_CONTROL_BASEADDR
#define KV_GQA_CONTROL_BASEADDR 0xB0000000U
#endif
#ifndef KV_GQA_CONTROL_R_BASEADDR
#define KV_GQA_CONTROL_R_BASEADDR 0xB0010000U
#endif
#ifndef KV_GQA_PL_DDR_K_BASEADDR
#define KV_GQA_PL_DDR_K_BASEADDR 0x00000000ULL
#endif
#ifndef KV_GQA_PL_DDR_V_BASEADDR
#define KV_GQA_PL_DDR_V_BASEADDR 0x00C00000ULL
#endif

typedef struct {
    uint32_t layer_id;
    uint32_t start_pos;
    uint32_t token_count;
    uint32_t flags;
} op_kv_gqa_ddr_params_t;

typedef struct {
    uint32_t cache_len;
    uint32_t debug_bytes;
    uint32_t hw_time_us;
    const uint8_t *k_debug_payload;
    const uint8_t *v_debug_payload;
} op_kv_gqa_ddr_result_t;

int op_kv_gqa_ddr_init(void);

int op_kv_gqa_ddr_run(
    const op_kv_gqa_ddr_params_t *params,
    const uint8_t *k_payload,
    const uint8_t *v_payload,
    op_kv_gqa_ddr_result_t *result);

#endif
