#include <stdio.h>
#include "m8_attn.h"
#include "m8_attn_test.h"


// (B,T,N,D)
void print_data1(half *data, int B, int T, int N, int D, std::string name)
{
    printf(">>>> name: %s\n", name.c_str());
    for (int ib = 0; ib < B; ib++)
        for (int it = 0; it < T; it++)
        {
            int off = (ib * T + it) * N * D;
            printf(">> B/T: %d/%d\n", ib, it);
            for (int i = 0; i < N; i++)
            {
                for (int j = 0; j < D; j++)
                    printf("%.4g ", (float)data[i * D + j + off]);
                printf("\n");
            }
        }
}
// (B,N,T,D)
void print_data2(half *data, int B, int T, int N, int D, std::string name)
{
    printf(">>>> name: %s\n", name.c_str());
    for (int ib = 0; ib < B; ib++)
        for (int it = 0; it < T; it++)
        {
            int off = (ib * N * T + it) * D;
            printf(">> B/T: %d/%d\n", ib, it);
            for (int i = 0; i < N; i++)
            {
                for (int j = 0; j < D; j++)
                    printf("%.4g ", (float)data[i * T * D + j + off]);
                printf("\n");
            }
        }
}
// num
void compare_data(half *d1, half *d2, int num, const char *name)
{
    float sum = 0.0f;
    for (int i = 0; i < num; i++)
    {
        float diff = fabs((float)(d1[i] - d2[i]));
        sum += diff;
    }
    printf("==== '%s': %g, %g\n", name, sum, sum / num);
}


int main()
{
    static const int B = 1;
    static const int T = 1;
    static const int D = 64;
    static const int A = 14;
    static const int K = 2;
    static const int CL = 43;

    const int num_q = B * A * T * D;
    const int num_k = B * K * CL * D;
    const int num_w = B * A * T * CL;
    const int num_o = B * T * (A * D);

    static half in_q[num_q], in_k[num_k], in_v[num_k];
    static half attn_weights[num_w];
    static half gold_weights[num_w];
    static half attn_output[num_o];
    static half gold_output[num_o];

    memcpy(in_q, attention_q_after_rope, 2 * num_q);
    memcpy(in_k, attention_k_cache_after_update, 2 * num_k);
    memcpy(in_v, attention_v_cache_after_update, 2 * num_k);
    // memcpy(gold_weights, attention_qk_scores_after_mask, 2 * num_w);
    // print_data2(gold_weights, B, T, A, CL, "gold_weights");
    memcpy(gold_weights, attention_softmax_weights, 2 * num_w);
    memcpy(gold_output, attention_output_projection_input, 2 * num_o);

    m8_attn_D64(
        attn_output, attn_weights, in_q, in_k, in_v,
        B, T, K, A / K, CL);

    print_data2(attn_weights, B, T, A, CL, "attn_weights");
    print_data2(gold_weights, B, T, A, CL, "gold_weights");
    compare_data(attn_weights, gold_weights, num_w, "weights");
    print_data1(attn_output, B, T, A, CL, "attn_output");
    print_data1(gold_output, B, T, A, CL, "gold_output");
    compare_data(attn_output, gold_weights, num_w, "output");
    printf("Test completed.\n");

    return 0;
}
