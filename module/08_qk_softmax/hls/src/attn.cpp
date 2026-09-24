#include "attn.h"

#define QWEN25_T_MAX 36
#define QWEN25_CL_MAX 2048
#define QWEN25_A_SIZE 14
#define QWEN25_K_SIZE 2
#define QWEN25_G_SIZE 7
#define QWEN25_D_SIZE 64
#define QWEN25_LAYER_COUNT 24
#define QWEN25_PL_KV_CACHE_STRIDE 2048
#define QWEN25_ATTN_SCALE 0.125f

static int qwen25_pl_kv_offset(int layer_id, int kv_head, int token_index, int dim, int cache_stride)
{
    return (((layer_id * QWEN25_K_SIZE + kv_head) * cache_stride + token_index) *
            QWEN25_D_SIZE + dim);
}

// q (B,A,T,D); kv (B,K,CL,D); A=K*G
// output (B,T,A*D); weights (B,A,T,CL)
//
// causal=1 is used for prefill. In that mode positions ic > it are masked.
// causal=0 is used for decode/window attention and all CL keys are visible.
// use_pl_kv=1 reads K/V from the PL DDR cache layout [layer][kv_head][2048][64].
// use_pl_kv=0 keeps the original compact K/V input layout [B][kv_head][CL][64].
void qwen25_attn_bf16(
    const bf16_t *in_q,
    const bf16_t *in_k,
    const bf16_t *in_v,
    bf16_t *attn_output,
    bf16_t *attn_weights,
    int B,
    int T,
    int CL,
    int causal,
    const bf16_t *pl_k_cache,
    const bf16_t *pl_v_cache,
    int layer_id,
    int cache_stride,
    int use_pl_kv)
{
#pragma HLS INTERFACE m_axi port = in_q offset = slave bundle = gmem0 max_read_burst_length = 64 depth = 32256
#pragma HLS INTERFACE m_axi port = in_k offset = slave bundle = gmem1 max_read_burst_length = 64 depth = 262144
#pragma HLS INTERFACE m_axi port = in_v offset = slave bundle = gmem2 max_read_burst_length = 64 depth = 262144
#pragma HLS INTERFACE m_axi port = attn_output offset = slave bundle = gmem3 max_write_burst_length = 64 depth = 32256
#pragma HLS INTERFACE m_axi port = attn_weights offset = slave bundle = gmem4 max_write_burst_length = 64 depth = 1032192
#pragma HLS INTERFACE m_axi port = pl_k_cache offset = slave bundle = gmem5 max_read_burst_length = 64 depth = 6291456
#pragma HLS INTERFACE m_axi port = pl_v_cache offset = slave bundle = gmem6 max_read_burst_length = 64 depth = 6291456
#pragma HLS INTERFACE s_axilite port = in_q bundle = control
#pragma HLS INTERFACE s_axilite port = in_k bundle = control
#pragma HLS INTERFACE s_axilite port = in_v bundle = control
#pragma HLS INTERFACE s_axilite port = attn_output bundle = control
#pragma HLS INTERFACE s_axilite port = attn_weights bundle = control
#pragma HLS INTERFACE s_axilite port = B bundle = control
#pragma HLS INTERFACE s_axilite port = T bundle = control
#pragma HLS INTERFACE s_axilite port = CL bundle = control
#pragma HLS INTERFACE s_axilite port = causal bundle = control
#pragma HLS INTERFACE s_axilite port = pl_k_cache bundle = control
#pragma HLS INTERFACE s_axilite port = pl_v_cache bundle = control
#pragma HLS INTERFACE s_axilite port = layer_id bundle = control
#pragma HLS INTERFACE s_axilite port = cache_stride bundle = control
#pragma HLS INTERFACE s_axilite port = use_pl_kv bundle = control
#pragma HLS INTERFACE s_axilite port = return bundle = control

    float q_local[QWEN25_T_MAX * QWEN25_D_SIZE];
    float k_local[QWEN25_CL_MAX * QWEN25_D_SIZE];
    float v_local[QWEN25_CL_MAX * QWEN25_D_SIZE];
    float w_local[QWEN25_T_MAX * QWEN25_CL_MAX];
    float o_local[QWEN25_T_MAX * QWEN25_D_SIZE];
    float w_row1[QWEN25_CL_MAX];
    float w_row2[QWEN25_CL_MAX];
#pragma HLS ARRAY_PARTITION variable = q_local dim = 1 cyclic factor = 64
#pragma HLS ARRAY_PARTITION variable = k_local dim = 1 cyclic factor = 64
#pragma HLS ARRAY_PARTITION variable = v_local dim = 1 block factor = 64
#pragma HLS ARRAY_PARTITION variable = w_local dim = 1 cyclic factor = 64
#pragma HLS ARRAY_PARTITION variable = o_local dim = 1 cyclic factor = 64
#pragma HLS ARRAY_PARTITION variable = w_row1 dim = 1 cyclic factor = 64
#pragma HLS ARRAY_PARTITION variable = w_row2 dim = 1 cyclic factor = 64

    const int kv_cache_stride =
        (cache_stride > 0 && cache_stride <= QWEN25_PL_KV_CACHE_STRIDE)
            ? cache_stride
            : QWEN25_PL_KV_CACHE_STRIDE;

loop_BKV:
    for (int itr0 = 0, ib = 0, ik = 0; itr0 < B * QWEN25_K_SIZE; itr0++, ik++)
    {
#pragma HLS LOOP_TRIPCOUNT min = 2 max = 2
        if (ik == QWEN25_K_SIZE)
        {
            ik = 0;
            ib++;
        }

        const int txd = T * QWEN25_D_SIZE;
        const int clxd = CL * QWEN25_D_SIZE;
        const int txcl = T * CL;

        if (use_pl_kv != 0)
        {
        read_KV_pl:
            for (int itr = 0, ic = 0, id = 0;
                 itr < clxd;
                 itr++, id++)
            {
#pragma HLS LOOP_TRIPCOUNT min = 64 max = 131072
                if (id == QWEN25_D_SIZE)
                {
                    id = 0;
                    ic++;
                }
                const int pl_offset = qwen25_pl_kv_offset(layer_id, ik, ic, id, kv_cache_stride);
                k_local[itr] = bf16_to_float(pl_k_cache[pl_offset]);
                v_local[itr] = bf16_to_float(pl_v_cache[pl_offset]);
            }
        }
        else
        {
        read_KV_compact:
            for (int itr = 0, id = 0, off_kv = (ib * QWEN25_K_SIZE + ik) * clxd;
                 itr < clxd;
                 itr++, id++)
            {
#pragma HLS LOOP_TRIPCOUNT min = 64 max = 131072
                if (id == QWEN25_D_SIZE)
                {
                    id = 0;
                }
                k_local[itr] = bf16_to_float(in_k[off_kv + itr]);
                v_local[itr] = bf16_to_float(in_v[off_kv + itr]);
            }
        }

    loop_GQ:
        for (int ig = 0; ig < QWEN25_G_SIZE; ig++)
        {
#pragma HLS LOOP_TRIPCOUNT min = 7 max = 7
            int ia = ik * QWEN25_G_SIZE + ig;

        read_Q:
            for (int itr = 0, off_q = (ib * QWEN25_A_SIZE + ia) * txd; itr < txd; itr++)
            {
#pragma HLS LOOP_TRIPCOUNT min = 64 max = 2304
                q_local[itr] = bf16_to_float(in_q[off_q + itr]);
            }

        weight_T:
            for (int it = 0; it < T; it++)
            {
#pragma HLS LOOP_TRIPCOUNT min = 1 max = 36
                float max_score = 0.0f;
                float sum_exp = 0.0f;

            score_CL:
                for (int ic = 0; ic < CL; ic++)
                {
#pragma HLS LOOP_TRIPCOUNT min = 1 max = 2048
                    float acc = 0.0f;
                score_D:
                    for (int id = 0; id < QWEN25_D_SIZE; id++)
                    {
                        acc += q_local[it * QWEN25_D_SIZE + id] * k_local[ic * QWEN25_D_SIZE + id];
                    }
                    float cur_score = acc * QWEN25_ATTN_SCALE;
                    const int masked = (causal != 0 && ic > it);
                    if (masked)
                    {
                        cur_score = -3.402823466e+38f;
                    }
                    if (ic == 0 || max_score < cur_score)
                    {
                        max_score = cur_score;
                    }
                    w_row1[ic] = cur_score;
                }

            exp_CL:
                for (int ic = 0; ic < CL; ic++)
                {
#pragma HLS LOOP_TRIPCOUNT min = 1 max = 2048
                    float cur_exp = 0.0f;
                    if (causal == 0 || ic <= it)
                    {
                        cur_exp = hls::expf(w_row1[ic] - max_score);
                    }
                    sum_exp += cur_exp;
                    w_row2[ic] = cur_exp;
                }

                float softmax_factor = 1.0f / sum_exp;

            softmax_CL:
                for (int ic = 0; ic < CL; ic++)
                {
#pragma HLS LOOP_TRIPCOUNT min = 1 max = 2048
                    w_local[it * QWEN25_CL_MAX + ic] = w_row2[ic] * softmax_factor;
                }
            }

        output_T:
            for (int it = 0; it < T; it++)
            {
#pragma HLS LOOP_TRIPCOUNT min = 1 max = 36
            output_D:
                for (int id = 0; id < QWEN25_D_SIZE; id++)
                {
                    float acc = 0.0f;
                output_CL:
                    for (int ic = 0; ic < CL; ic++)
                    {
#pragma HLS LOOP_TRIPCOUNT min = 1 max = 2048
                        acc += w_local[it * QWEN25_CL_MAX + ic] * v_local[ic * QWEN25_D_SIZE + id];
                    }
                    o_local[it * QWEN25_D_SIZE + id] = acc;
                }
            }

        write_W:
            for (int itr = 0, it = 0, ic = 0, off_w = (ib * QWEN25_A_SIZE + ia) * txcl; itr < txcl; itr++, ic++)
            {
#pragma HLS LOOP_TRIPCOUNT min = 1 max = 73728
                if (ic == CL)
                {
                    ic = 0;
                    it++;
                }
                attn_weights[off_w + itr] = float_to_bf16(w_local[it * QWEN25_CL_MAX + ic]);
            }

        write_O:
            for (int itr = 0, it = 0, id = 0, off_o = (ib * T * QWEN25_A_SIZE + ia) * QWEN25_D_SIZE; itr < txd; itr++, id++)
            {
#pragma HLS LOOP_TRIPCOUNT min = 64 max = 2304
                if (id == QWEN25_D_SIZE)
                {
                    id = 0;
                    it++;
                }
                attn_output[off_o + it * QWEN25_A_SIZE * QWEN25_D_SIZE + id] = float_to_bf16(o_local[it * QWEN25_D_SIZE + id]);
            }
        }
    }
}
