#include "m5_rope.h"

// LOOP_TRIPCOUNT
const unsigned int tc_b = 1;
const unsigned int tc_t = 1;
const unsigned int tc_a = 14;
const unsigned int tc_k = 2;
const unsigned int tc_d = 64;
const unsigned int tc_dh = 32;
const unsigned int tc_a_d = tc_a * tc_d;
const unsigned int tc_k_d = tc_k * tc_d;

// q_proj (B,T,A*D); q_states (B,A,T,D)
// k_proj (B,T,K*D); k_states (B,K,T,D)
// rope_cos/sin (B,T,D)
void m5_rope_D64(
    half *q_states, half *k_states,
    half *q_proj, half *k_proj,
    half *rope_cos, half *rope_sin,
    int B, int T, int A, int K)
{
#pragma HLS INTERFACE m_axi port = q_states depth = 896
#pragma HLS INTERFACE m_axi port = k_states depth = 128
#pragma HLS INTERFACE m_axi port = q_proj depth = 896
#pragma HLS INTERFACE m_axi port = k_proj depth = 128
#pragma HLS INTERFACE m_axi port = rope_cos depth = 64
#pragma HLS INTERFACE m_axi port = rope_sin depth = 64

    int D = MAX_D;
    int DH = D >> 1;

    half rcos[MAX_D], rsin[MAX_D];
    half qi[MAX_A * MAX_D], ki[MAX_K * MAX_D];
    half qo[MAX_A * MAX_D], ko[MAX_K * MAX_D];
#pragma HLS ARRAY_PARTITION variable = rcos dim = 1 complete
#pragma HLS ARRAY_PARTITION variable = rsin dim = 1 complete
#pragma HLS ARRAY_PARTITION variable = qi dim = 1 cyclic factor = 32 // DH
#pragma HLS ARRAY_PARTITION variable = ki dim = 1 cyclic factor = 32 // DH
#pragma HLS ARRAY_PARTITION variable = qo dim = 1 cyclic factor = 32 // DH
#pragma HLS ARRAY_PARTITION variable = ko dim = 1 cyclic factor = 32 // DH

loop_B:
    for (int ib = 0; ib < B; ib++)
    {
#pragma HLS LOOP_TRIPCOUNT min = tc_b max = tc_b
    loop_T:
        for (int it = 0; it < T; it++)
        {
#pragma HLS LOOP_TRIPCOUNT min = tc_t max = tc_t

            // read
            int off_cs = (ib * T + it) * D;
            int off_qi = (ib * T + it) * A * D;
            int off_ki = (ib * T + it) * K * D;
            int off_qo = (ib * A * T + it) * D;
            int off_ko = (ib * K * T + it) * D;
        read_RoPE:
            for (int itr = 0; itr < D; itr++)
            {
#pragma HLS LOOP_TRIPCOUNT min = tc_d max = tc_d
                rcos[itr] = rope_cos[off_cs + itr];
                rsin[itr] = rope_sin[off_cs + itr];
            }
        read_Q:
            for (int itr = 0, i = 0, j = 0; itr < A * D; itr++, j++)
            {
#pragma HLS LOOP_TRIPCOUNT min = tc_a_d max = tc_a_d
                if (j == D)
                {
                    j = 0;
                    i++;
                }
                qi[i * MAX_D + j] = q_proj[off_qi + itr];
            }
        read_K:
            for (int itr = 0, i = 0, j = 0; itr < K * D; itr++, j++)
            {
#pragma HLS LOOP_TRIPCOUNT min = tc_k_d max = tc_k_d
                if (j == D)
                {
                    j = 0;
                    i++;
                }
                ki[i * MAX_D + j] = k_proj[off_ki + itr];
            }

            // compute
        loop_A:
            for (int ia = 0; ia < A; ia++)
            {
#pragma HLS LOOP_TRIPCOUNT min = tc_a max = tc_a
            loop_AD:
                for (int id = 0; id < DH; id++)
                {
#pragma HLS LOOP_TRIPCOUNT min = tc_dh max = tc_dh
                    half cos1, cos2, sin1, sin2;
                    cos1 = rcos[id];
                    cos2 = rcos[id + DH];
                    sin1 = rsin[id];
                    sin2 = rsin[id + DH];
                    half qi1, qi2, qo1, qo2;
                    int off = ia * MAX_D + id;
                    qi1 = qi[off];
                    qi2 = qi[off + DH];
                    qo1 = qi1 * cos1 - qi2 * sin1;
                    qo2 = qi2 * cos2 + qi1 * sin2;
                    qo[off] = qo1;
                    qo[off + DH] = qo2;
                }
            }
        loop_K:
            for (int ik = 0; ik < K; ik++)
            {
#pragma HLS LOOP_TRIPCOUNT min = tc_k max = tc_k
            loop_KD:
                for (int id = 0; id < DH; id++)
                {
#pragma HLS LOOP_TRIPCOUNT min = tc_dh max = tc_dh
                    half cos1, cos2, sin1, sin2;
                    cos1 = rcos[id];
                    cos2 = rcos[id + DH];
                    sin1 = rsin[id];
                    sin2 = rsin[id + DH];
                    half ki1, ki2, ko1, ko2;
                    int off = ik * MAX_D + id;
                    ki1 = ki[off];
                    ki2 = ki[off + DH];
                    ko1 = ki1 * cos1 - ki2 * sin1;
                    ko2 = ki2 * cos2 + ki1 * sin2;
                    ko[off] = ko1;
                    ko[off + DH] = ko2;
                }
            }
            /*
        loop_D:
            for (int id = 0; id < DH; id++)
            {
#pragma HLS LOOP_TRIPCOUNT min = tc_dh max = tc_dh
                half cos1, cos2, sin1, sin2;
                cos1 = rcos[id];
                cos2 = rcos[id + DH];
                sin1 = rsin[id];
                sin2 = rsin[id + DH];
            loop_A:
                for (int ia = 0; ia < A; ia++)
                {
#pragma HLS LOOP_TRIPCOUNT min = tc_a max = tc_a
                    half qi1, qi2, qo1, qo2;
                    int off = ia * MAX_D + id;
                    qi1 = qi[off];
                    qi2 = qi[off + DH];
                    qo1 = qi1 * cos1 - qi2 * sin1;
                    qo2 = qi2 * cos2 + qi1 * sin2;
                    qo[off] = qo1;
                    qo[off + DH] = qo2;
                }
            loop_K:
                for (int ik = 0; ik < K; ik++)
                {
#pragma HLS LOOP_TRIPCOUNT min = tc_k max = tc_k
                    half ki1, ki2, ko1, ko2;
                    int off = ik * MAX_D + id;
                    ki1 = ki[off];
                    ki2 = ki[off + DH];
                    ko1 = ki1 * cos1 - ki2 * sin1;
                    ko2 = ki2 * cos2 + ki1 * sin2;
                    ko[off] = ko1;
                    ko[off + DH] = ko2;
                }
            }
            */

            // write
        write_Q:
            for (int itr = 0, i = 0, j = 0; itr < A * D; itr++, j++)
            {
#pragma HLS LOOP_TRIPCOUNT min = tc_a_d max = tc_a_d
                if (j == D)
                {
                    j = 0;
                    i++;
                }
                q_states[off_qo + i * T * D + j] = qo[i * MAX_D + j];
            }
        write_K:
            for (int itr = 0, i = 0, j = 0; itr < K * D; itr++, j++)
            {
#pragma HLS LOOP_TRIPCOUNT min = tc_k_d max = tc_k_d
                if (j == D)
                {
                    j = 0;
                    i++;
                }
                k_states[off_ko + i * T * D + j] = ko[i * MAX_D + j];
            }
        }
    }
}
