#include "m8_attn.h"
#include "hls_math.h"

// LOOP_TRIPCOUNT
const unsigned int tc_b = 1;
const unsigned int tc_t = 1;
const unsigned int tc_k = 2;
const unsigned int tc_g = 7;
const unsigned int tc_d = 64;
const unsigned int tc_cl = 43;
const unsigned int tc_max_d = MAX_D;
const unsigned int tc_max_cl = MAX_CL;
const unsigned int tc_t_d = tc_t * tc_d;
const unsigned int tc_cl_d = tc_cl * tc_d;
const unsigned int tc_t_cl = tc_t * tc_cl;

// q (B,A,T,D); kv (B,K,CL,D); A = K * G
// mask (B,A,T,CL) TODO
// output (B,T,A*D); weights (B,A,T,CL)
void m8_attn_D64(
    half *attn_output, half *attn_weights,
    half *in_q, half *in_k, half *in_v,
    int B, int T, int K, int G, int CL)
{
#pragma HLS INTERFACE m_axi port = attn_output depth = 896
#pragma HLS INTERFACE m_axi port = attn_weights depth = 602
#pragma HLS INTERFACE m_axi port = in_q depth = 896
#pragma HLS INTERFACE m_axi port = in_k depth = 5504
#pragma HLS INTERFACE m_axi port = in_v depth = 5504

    int A = K * G;
    int D = MAX_D;
    float scale = 0.125; // 1/sqrt(D)

    half q_local[MAX_T * MAX_D];
    half k_local[MAX_CL * MAX_D];
    half v_local[MAX_CL * MAX_D];
    half w_local[MAX_T * MAX_CL];
    half o_local[MAX_T * MAX_D];
    float w_row1[MAX_CL];
    float w_row2[MAX_CL];
#pragma HLS ARRAY_PARTITION variable = q_local dim = 1 cyclic factor = 64 // D
#pragma HLS ARRAY_PARTITION variable = k_local dim = 1 cyclic factor = 64 // D
#pragma HLS ARRAY_PARTITION variable = v_local dim = 1 block factor = 64  // D
#pragma HLS ARRAY_PARTITION variable = w_local dim = 1 cyclic factor = 64 // CL
#pragma HLS ARRAY_PARTITION variable = o_local dim = 1 cyclic factor = 64 // D
#pragma HLS ARRAY_PARTITION variable = w_row1 dim = 1 complete            // CL
#pragma HLS ARRAY_PARTITION variable = w_row2 dim = 1 complete            // CL

loop_B:
    for (int ib = 0; ib < B; ib++)
    {
#pragma HLS LOOP_TRIPCOUNT min = tc_b max = tc_b
    loop_KV:
        for (int ik = 0; ik < K; ik++)
        {
#pragma HLS LOOP_TRIPCOUNT min = tc_k max = tc_k

            // read KV
            int off_kv = (ib * K + ik) * CL * D;
        read_K:
            for (int itr = 0, i = 0, j = 0; itr < CL * D; itr++, j++)
            {
#pragma HLS LOOP_TRIPCOUNT min = tc_cl_d max = tc_cl_d
                if (j == D)
                {
                    j = 0;
                    i++;
                }
                k_local[i * MAX_D + j] = in_k[off_kv + itr];
            }
        read_V:
            for (int itr = 0, i = 0, j = 0; itr < CL * D; itr++, j++)
            {
#pragma HLS LOOP_TRIPCOUNT min = tc_cl_d max = tc_cl_d
                if (j == D)
                {
                    j = 0;
                    i++;
                }
                v_local[i * MAX_D + j] = in_v[off_kv + itr];
            }

        loop_GQ:
            for (int ig = 0; ig < G; ig++)
            {
#pragma HLS LOOP_TRIPCOUNT min = tc_g max = tc_g

                // read Q
                int ia = ik * G + ig;
                int off_q = (ib * A + ia) * T * D;
                int off_w = (ib * A + ia) * T * CL;
                int off_o = (ib * T * A + ia) * D;
            read_Q:
                for (int itr = 0, i = 0, j = 0; itr < T * D; itr++, j++)
                {
#pragma HLS LOOP_TRIPCOUNT min = tc_t_d max = tc_t_d
                    if (j == D)
                    {
                        j = 0;
                        i++;
                    }
                    q_local[i * MAX_D + j] = in_q[off_q + itr];
                }

                // weights = softmax(Q * K^T * scale + mask): (T,D) * (CL,D) -> (T,CL)
            weight1:
                for (int i = 0; i < T; i++)
                {
#pragma HLS LOOP_TRIPCOUNT min = tc_t max = tc_t
                    float max_score = 0;
                    float sum_exp = 0;
                weight2:
                    for (int j = 0; j < CL; j++)
                    {
#pragma HLS LOOP_TRIPCOUNT min = tc_cl max = tc_cl
                        float result = 0; // TODO: mask
                    weight3:
                        for (int k = 0; k < MAX_D; k++)
                        {
#pragma HLS LOOP_TRIPCOUNT min = tc_max_d max = tc_max_d
                            result += (float)q_local[i * MAX_D + k] * (float)k_local[j * MAX_D + k];
                        }
                        float cur_score = result * scale;
                        if (j == 0 || max_score < cur_score)
                            max_score = cur_score;
                        w_row1[j] = cur_score;
                    }
                weight4:
                    for (int j = 0; j < CL; j++)
                    {
#pragma HLS LOOP_TRIPCOUNT min = tc_cl max = tc_cl
                        float cur_exp = expf(w_row1[j] - max_score);
                        sum_exp += cur_exp;
                        w_row2[j] = cur_exp;
                    }
                    float softmax_factor = 1.0f / sum_exp;
                weight5:
                    for (int j = 0; j < CL; j++)
                    {
#pragma HLS LOOP_TRIPCOUNT min = tc_cl max = tc_cl
                        w_local[i * MAX_CL + j] = w_row2[j] * softmax_factor;
                    }
                }

                // output = weights * value: (T,CL) * (CL,D) -> (T,D)
            output1:
                for (int i = 0; i < T; i++)
                {
#pragma HLS LOOP_TRIPCOUNT min = tc_t max = tc_t
                output2:
                    for (int j = 0; j < D; j++)
                    {
#pragma HLS LOOP_TRIPCOUNT min = tc_d max = tc_d
                        float result = 0;
                    output3:
                        for (int k = 0; k < MAX_CL; k++)
                        {
#pragma HLS LOOP_TRIPCOUNT min = tc_max_cl max = tc_max_cl
                            result += (float)w_local[i * MAX_CL + k] * (float)v_local[k * MAX_D + j];
                        }
                        o_local[i * MAX_D + j] = result;
                    }
                }

                // write
            write_weight:
                for (int itr = 0, i = 0, j = 0; itr < T * CL; itr++, j++)
                {
#pragma HLS LOOP_TRIPCOUNT min = tc_t_cl max = tc_t_cl
                    if (j == CL)
                    {
                        j = 0;
                        i++;
                    }
                    attn_weights[off_w + itr] = w_local[i * MAX_CL + j];
                }
            write_output:
                for (int itr = 0, i = 0, j = 0; itr < T * D; itr++, j++)
                {
#pragma HLS LOOP_TRIPCOUNT min = tc_t_d max = tc_t_d
                    if (j == D)
                    {
                        j = 0;
                        i++;
                    }
                    attn_output[off_o + i * A * D + j] = o_local[i * MAX_D + j];
                }
            }
        }
    }
}
