#ifndef QWEN_KV_GQA_DDR_H
#define QWEN_KV_GQA_DDR_H

#include <ap_int.h>

// Qwen2.5-0.5B configuration. KV cache is stored in AXU9EGB PL DDR4.
static const int KV_DDR_NUM_LAYERS = 24;
static const int KV_DDR_NUM_Q_HEADS = 14;
static const int KV_DDR_NUM_KV_HEADS = 2;
static const int KV_DDR_HEAD_DIM = 64;
static const int KV_DDR_MAX_SEQ = 2048;
static const int KV_DDR_MAX_UPDATE_TOKENS = 64;
static const int KV_DDR_GROUP_SIZE = KV_DDR_NUM_Q_HEADS / KV_DDR_NUM_KV_HEADS;
static const int KV_DDR_LAYER_ELEMENTS = KV_DDR_NUM_KV_HEADS * KV_DDR_MAX_SEQ * KV_DDR_HEAD_DIM;
static const int KV_DDR_TOTAL_ELEMENTS = KV_DDR_NUM_LAYERS * KV_DDR_LAYER_ELEMENTS;
static const int KV_DDR_INPUT_ELEMENTS = KV_DDR_NUM_KV_HEADS * KV_DDR_MAX_UPDATE_TOKENS * KV_DDR_HEAD_DIM;
static const int KV_DDR_DEBUG_REPEAT_ELEMENTS = KV_DDR_NUM_Q_HEADS * KV_DDR_MAX_SEQ * KV_DDR_HEAD_DIM;

typedef ap_uint<16> kv_ddr_word_t;

enum KvDdrStatus { KV_DDR_OK = 0, KV_DDR_BAD_LAYER = 1, KV_DDR_BAD_RANGE = 2, KV_DDR_BAD_TOKEN_COUNT = 3 };

// One reusable IP for all 24 Transformer layers. k_cache and v_cache point to
// disjoint allocations in PL DDR4, each KV_DDR_TOTAL_ELEMENTS 16-bit words.
// k_input/v_input layout: [2][token_count][64]. Debug outputs are packed as
// [14][cache_len_after_update][64], matching the golden tensor with batch removed.
void qwen_kv_gqa_ddr(
    const kv_ddr_word_t *k_input,
    const kv_ddr_word_t *v_input,
    kv_ddr_word_t *k_cache,
    kv_ddr_word_t *v_cache,
    kv_ddr_word_t *k_repeated_debug,
    kv_ddr_word_t *v_repeated_debug,
    int layer_id,
    int start_pos,
    int token_count,
    int emit_repeated,
    int *cache_len_after_update,
    int *status
);

#endif
