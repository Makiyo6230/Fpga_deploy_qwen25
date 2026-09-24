#include "rope.h"

#define QWEN25_A_SIZE 14
#define QWEN25_K_SIZE 2
#define QWEN25_G_SIZE 7 // A/K
#define QWEN25_D_SIZE 64
#define QWEN25_DH_SIZE 32

// LOOP_TRIPCOUNT
const unsigned int tc_b_t = 36;

// q_proj (B,T,A*D); q_states (B,A,T,D)
// k_proj (B,T,K*D); k_states (B,K,T,D)
// rope_cos/sin (B,T,D)
void qwen25_rope_bf16(
    const bf16_t *q_proj,
    const bf16_t *k_proj,
    const bf16_t *rope_cos,
    const bf16_t *rope_sin,
    bf16_t *q_states,
    bf16_t *k_states,
    int B, int T)
{
#pragma HLS INTERFACE m_axi port = q_proj offset = slave bundle = gmem0 max_read_burst_length = 64 depth = 32256
#pragma HLS INTERFACE m_axi port = k_proj offset = slave bundle = gmem1 max_read_burst_length = 64 depth = 4608
#pragma HLS INTERFACE m_axi port = rope_cos offset = slave bundle = gmem2 max_read_burst_length = 64 depth = 2304
#pragma HLS INTERFACE m_axi port = rope_sin offset = slave bundle = gmem3 max_read_burst_length = 64 depth = 2304
#pragma HLS INTERFACE m_axi port = q_states offset = slave bundle = gmem4 max_write_burst_length = 64 depth = 32256
#pragma HLS INTERFACE m_axi port = k_states offset = slave bundle = gmem5 max_write_burst_length = 64 depth = 4608
#pragma HLS INTERFACE s_axilite port = q_proj bundle = control
#pragma HLS INTERFACE s_axilite port = k_proj bundle = control
#pragma HLS INTERFACE s_axilite port = rope_cos bundle = control
#pragma HLS INTERFACE s_axilite port = rope_sin bundle = control
#pragma HLS INTERFACE s_axilite port = q_states bundle = control
#pragma HLS INTERFACE s_axilite port = k_states bundle = control
#pragma HLS INTERFACE s_axilite port = B bundle = control
#pragma HLS INTERFACE s_axilite port = T bundle = control
#pragma HLS INTERFACE s_axilite port = return bundle = control

    float rcos[QWEN25_D_SIZE];
    float rsin[QWEN25_D_SIZE];
#pragma HLS ARRAY_PARTITION variable = rcos dim = 1 complete
#pragma HLS ARRAY_PARTITION variable = rsin dim = 1 complete

loop_BT:
    for (int itr_bt = 0, ib = 0, it = 0; itr_bt < B * T; itr_bt++, it++)
    {
#pragma HLS LOOP_TRIPCOUNT min = tc_b_t max = tc_b_t
        if (it == T)
        {
            it = 0;
            ib++;
        }

        int off_cs = (ib * T + it) * QWEN25_D_SIZE;
        int off_qi = (ib * T + it) * QWEN25_A_SIZE * QWEN25_D_SIZE;
        int off_ki = (ib * T + it) * QWEN25_K_SIZE * QWEN25_D_SIZE;
        int off_qo = (ib * QWEN25_A_SIZE * T + it) * QWEN25_D_SIZE;
        int off_ko = (ib * QWEN25_K_SIZE * T + it) * QWEN25_D_SIZE;

    read_RoPE:
        for (int itr = 0; itr < QWEN25_D_SIZE; itr++)
        {
#pragma HLS PIPELINE II = 2
            rcos[itr] = bf16_to_float(rope_cos[off_cs + itr]);
            rsin[itr] = bf16_to_float(rope_sin[off_cs + itr]);
        }

    loop_Q:
        for (int itr = 0, i = 0, j = 0; itr < QWEN25_A_SIZE * QWEN25_DH_SIZE; itr++, j++)
        {
#pragma HLS PIPELINE II = 2
            if (j == QWEN25_DH_SIZE)
            {
                j = 0;
                i++;
            }
            int j2 = j + QWEN25_DH_SIZE;
            int off_in = off_qi + i * QWEN25_D_SIZE;
            int off_out = off_qo + i * T * QWEN25_D_SIZE;
            float cos1 = rcos[j];
            float cos2 = rcos[j2];
            float sin1 = rsin[j];
            float sin2 = rsin[j2];
            float in1 = bf16_to_float(q_proj[off_in + j]);
            float in2 = bf16_to_float(q_proj[off_in + j2]);
            float out1 = in1 * cos1 - in2 * sin1;
            float out2 = in2 * cos2 + in1 * sin2;
            q_states[off_out + j] = float_to_bf16(out1);
            q_states[off_out + j2] = float_to_bf16(out2);
        }

    loop_K:
        for (int itr = 0, i = 0, j = 0; itr < QWEN25_K_SIZE * QWEN25_DH_SIZE; itr++, j++)
        {
#pragma HLS PIPELINE II = 2
            if (j == QWEN25_DH_SIZE)
            {
                j = 0;
                i++;
            }
            int j2 = j + QWEN25_DH_SIZE;
            int off_in = off_ki + i * QWEN25_D_SIZE;
            int off_out = off_ko + i * T * QWEN25_D_SIZE;
            float cos1 = rcos[j];
            float cos2 = rcos[j2];
            float sin1 = rsin[j];
            float sin2 = rsin[j2];
            float in1 = bf16_to_float(k_proj[off_in + j]);
            float in2 = bf16_to_float(k_proj[off_in + j2]);
            float out1 = in1 * cos1 - in2 * sin1;
            float out2 = in2 * cos2 + in1 * sin2;
            k_states[off_out + j] = float_to_bf16(out1);
            k_states[off_out + j2] = float_to_bf16(out2);
        }
    }
}
