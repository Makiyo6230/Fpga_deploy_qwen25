#include <stdio.h>
#include "m5_rope.h"
#include "m5_rope_test.h"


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
    printf("==== '%s': %f, %f\n", name, sum, sum / num);
}


int main()
{
    static const int B = 1;
    static const int T = 1;
    static const int D = 64;
    static const int A = 14;
    static const int K = 2;

    const int num_cs = B * T * D;
    const int num_q = B * T * A * D;
    const int num_k = B * T * K * D;

    static half rope_cos[num_cs];
    static half rope_sin[num_cs];
    static half q_proj[num_q];
    static half q_states[num_q];
    static half q_golden[num_q];
    static half k_proj[num_k];
    static half k_states[num_k];
    static half k_golden[num_k];

    memcpy(rope_cos, attention_rope_cos, 2 * num_cs);
    memcpy(rope_sin, attention_rope_sin, 2 * num_cs);
    memcpy(q_proj, attention_q_projection, 2 * num_q);
    memcpy(k_proj, attention_k_projection, 2 * num_k);
    memcpy(q_golden, attention_q_after_rope, 2 * num_q);
    memcpy(k_golden, attention_k_after_rope, 2 * num_k);

    m5_rope_D64(
        q_states, k_states, q_proj, k_proj,
        rope_cos, rope_sin, B, T, A, K);

    print_data2(q_states, B, T, A, D, "rope_q");
    print_data2(q_golden, B, T, A, D, "rope_q");
    compare_data(q_states, q_golden, num_q, "rope_q");
    print_data2(k_states, B, T, K, D, "rope_k");
    print_data2(k_golden, B, T, K, D, "rope_k");
    compare_data(k_states, k_golden, num_k, "rope_k");
    printf("Test completed.\n");

    return 0;
}
