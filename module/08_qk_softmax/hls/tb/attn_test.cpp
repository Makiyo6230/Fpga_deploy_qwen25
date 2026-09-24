#include <math.h>
#include <stdio.h>
#include <string.h>

#include "attn.h"
#include "../qwen25_attn_prefill/attn_test_BF16_00_00.h"
#include "../qwen25_attn_decode/attn_test_BF16_07_00.h"

#define TEST_PL_LAYERS 24
#define TEST_PL_KV_HEADS 2
#define TEST_PL_CACHE_STRIDE 2048
#define TEST_HEAD_DIM 64

static bf16_t pl_k_cache[TEST_PL_LAYERS * TEST_PL_KV_HEADS * TEST_PL_CACHE_STRIDE * TEST_HEAD_DIM];
static bf16_t pl_v_cache[TEST_PL_LAYERS * TEST_PL_KV_HEADS * TEST_PL_CACHE_STRIDE * TEST_HEAD_DIM];

static void compare_data(bf16_t *actual, const uint16_t *gold, int num, const char *name)
{
    float sum = 0.0f;
    float max_diff = 0.0f;
    for (int i = 0; i < num; i++)
    {
        float diff = fabs(bf16_to_float(actual[i]) - bf16_to_float((bf16_t)gold[i]));
        sum += diff;
        if (diff > max_diff)
        {
            max_diff = diff;
        }
    }
    printf("==== '%s': sum=%f mean=%f max=%f\n", name, sum, sum / num, max_diff);
}

static void load_pl_cache(bf16_t *destination, const bf16_t *compact, int layer_id, int CL)
{
    for (int ik = 0; ik < TEST_PL_KV_HEADS; ik++)
    {
        for (int ic = 0; ic < CL; ic++)
        {
            for (int id = 0; id < TEST_HEAD_DIM; id++)
            {
                const int compact_offset = (ik * CL + ic) * TEST_HEAD_DIM + id;
                const int cache_offset =
                    ((layer_id * TEST_PL_KV_HEADS + ik) * TEST_PL_CACHE_STRIDE + ic) *
                        TEST_HEAD_DIM +
                    id;
                destination[cache_offset] = compact[compact_offset];
            }
        }
    }
}

int main()
{
    const int B = 1;
    const int D = 64;
    const int A = 14;
    const int K = 2;

    {
        const int T = 36;
        const int CL = 36;
        const int num_q = B * A * T * D;
        const int num_k = B * K * CL * D;
        const int num_w = B * A * T * CL;
        const int num_o = B * T * (A * D);

        static bf16_t in_q[num_q], in_k[num_k], in_v[num_k];
        static bf16_t attn_weights[num_w];
        static bf16_t attn_output[num_o];

        memcpy(in_q, BF16_00_00_attention_q_after_rope, 2 * num_q);
        memcpy(in_k, BF16_00_00_attention_k_cache_after_update, 2 * num_k);
        memcpy(in_v, BF16_00_00_attention_v_cache_after_update, 2 * num_k);
        qwen25_attn_bf16(in_q, in_k, in_v, attn_output, attn_weights, B, T, CL, 1, 0, 0, 0, TEST_PL_CACHE_STRIDE, 0);
        compare_data(attn_weights, BF16_00_00_attention_softmax_weights, num_w, "prefill_weights");
        compare_data(attn_output, BF16_00_00_attention_output_projection_input, num_o, "prefill_output");

        load_pl_cache(pl_k_cache, in_k, 0, CL);
        load_pl_cache(pl_v_cache, in_v, 0, CL);
        memset(attn_weights, 0, 2 * num_w);
        memset(attn_output, 0, 2 * num_o);
        qwen25_attn_bf16(in_q, in_k, in_v, attn_output, attn_weights, B, T, CL, 1,
                         pl_k_cache, pl_v_cache, 0, TEST_PL_CACHE_STRIDE, 1);
        compare_data(attn_weights, BF16_00_00_attention_softmax_weights, num_w, "prefill_plkv_weights");
        compare_data(attn_output, BF16_00_00_attention_output_projection_input, num_o, "prefill_plkv_output");
    }

    {
        const int T = 1;
        const int CL = 43;
        const int num_q = B * A * T * D;
        const int num_k = B * K * CL * D;
        const int num_w = B * A * T * CL;
        const int num_o = B * T * (A * D);

        static bf16_t in_q[num_q], in_k[num_k], in_v[num_k];
        static bf16_t attn_weights[num_w];
        static bf16_t attn_output[num_o];

        memcpy(in_q, BF16_07_00_attention_q_after_rope, 2 * num_q);
        memcpy(in_k, BF16_07_00_attention_k_cache_after_update, 2 * num_k);
        memcpy(in_v, BF16_07_00_attention_v_cache_after_update, 2 * num_k);
        qwen25_attn_bf16(in_q, in_k, in_v, attn_output, attn_weights, B, T, CL, 0, 0, 0, 7, TEST_PL_CACHE_STRIDE, 0);
        compare_data(attn_weights, BF16_07_00_attention_softmax_weights, num_w, "decode_weights");
        compare_data(attn_output, BF16_07_00_attention_output_projection_input, num_o, "decode_output");

        load_pl_cache(pl_k_cache, in_k, 7, CL);
        load_pl_cache(pl_v_cache, in_v, 7, CL);
        memset(attn_weights, 0, 2 * num_w);
        memset(attn_output, 0, 2 * num_o);
        qwen25_attn_bf16(in_q, in_k, in_v, attn_output, attn_weights, B, T, CL, 0,
                         pl_k_cache, pl_v_cache, 7, TEST_PL_CACHE_STRIDE, 1);
        compare_data(attn_weights, BF16_07_00_attention_softmax_weights, num_w, "decode_plkv_weights");
        compare_data(attn_output, BF16_07_00_attention_output_projection_input, num_o, "decode_plkv_output");
    }

    printf("Unified attention test completed.\n");
    return 0;
}
