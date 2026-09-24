#include "kv_gqa_ddr.h"

static int cache_offset(int layer, int kv_head, int position, int dim) {
    return (((layer * KV_DDR_NUM_KV_HEADS + kv_head) * KV_DDR_MAX_SEQ + position) * KV_DDR_HEAD_DIM + dim);
}

static int input_offset(int kv_head, int token, int dim) {
    return ((kv_head * KV_DDR_MAX_UPDATE_TOKENS + token) * KV_DDR_HEAD_DIM + dim);
}

static int repeat_offset(int q_head, int position, int cache_len, int dim) {
    return ((q_head * cache_len + position) * KV_DDR_HEAD_DIM + dim);
}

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
) {
#pragma HLS INTERFACE m_axi port=k_input offset=slave bundle=gmem_in depth=KV_DDR_INPUT_ELEMENTS
#pragma HLS INTERFACE m_axi port=v_input offset=slave bundle=gmem_in depth=KV_DDR_INPUT_ELEMENTS
#pragma HLS INTERFACE m_axi port=k_cache offset=slave bundle=gmem_k_cache depth=KV_DDR_TOTAL_ELEMENTS
#pragma HLS INTERFACE m_axi port=v_cache offset=slave bundle=gmem_v_cache depth=KV_DDR_TOTAL_ELEMENTS
#pragma HLS INTERFACE m_axi port=k_repeated_debug offset=slave bundle=gmem_debug depth=KV_DDR_DEBUG_REPEAT_ELEMENTS
#pragma HLS INTERFACE m_axi port=v_repeated_debug offset=slave bundle=gmem_debug depth=KV_DDR_DEBUG_REPEAT_ELEMENTS
#pragma HLS INTERFACE m_axi port=cache_len_after_update offset=slave bundle=gmem_status depth=1
#pragma HLS INTERFACE m_axi port=status offset=slave bundle=gmem_status depth=1
#pragma HLS INTERFACE s_axilite port=layer_id bundle=control
#pragma HLS INTERFACE s_axilite port=start_pos bundle=control
#pragma HLS INTERFACE s_axilite port=token_count bundle=control
#pragma HLS INTERFACE s_axilite port=emit_repeated bundle=control
#pragma HLS INTERFACE s_axilite port=return bundle=control

    int local_status = KV_DDR_OK;
    int cache_len = 0;
    if (layer_id < 0 || layer_id >= KV_DDR_NUM_LAYERS) {
        local_status = KV_DDR_BAD_LAYER;
    } else if (token_count <= 0 || token_count > KV_DDR_MAX_UPDATE_TOKENS) {
        local_status = KV_DDR_BAD_TOKEN_COUNT;
    } else if (start_pos < 0 || start_pos + token_count > KV_DDR_MAX_SEQ) {
        local_status = KV_DDR_BAD_RANGE;
    } else {
        cache_len = start_pos + token_count;
        for (int kv_head = 0; kv_head < KV_DDR_NUM_KV_HEADS; ++kv_head) {
            for (int token = 0; token < token_count; ++token) {
                for (int dim = 0; dim < KV_DDR_HEAD_DIM; ++dim) {
#pragma HLS PIPELINE II=1
                    const int in = input_offset(kv_head, token, dim);
                    const int dst = cache_offset(layer_id, kv_head, start_pos + token, dim);
                    k_cache[dst] = k_input[in];
                    v_cache[dst] = v_input[in];
                }
            }
        }
    }

    if (emit_repeated && local_status == KV_DDR_OK) {
        for (int q_head = 0; q_head < KV_DDR_NUM_Q_HEADS; ++q_head) {
            const int kv_head = q_head / KV_DDR_GROUP_SIZE;
            for (int position = 0; position < cache_len; ++position) {
                for (int dim = 0; dim < KV_DDR_HEAD_DIM; ++dim) {
#pragma HLS PIPELINE II=1
                    const int src = cache_offset(layer_id, kv_head, position, dim);
                    const int dst = repeat_offset(q_head, position, cache_len, dim);
                    k_repeated_debug[dst] = k_cache[src];
                    v_repeated_debug[dst] = v_cache[src];
                }
            }
        }
    }
    *cache_len_after_update = cache_len;
    *status = local_status;
}
