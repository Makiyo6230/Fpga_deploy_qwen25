#include <stdio.h>
#include "rope.h"
#include "rope_test_BF16_00_00.h"
#include "rope_test_BF16_07_00.h"

// (B,T,N,D)
void print_data1(bf16_t *data, int B, int T, int N, int D, std::string name)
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
                    printf("%.4g ", bf16_to_float(data[i * D + j + off]));
                printf("\n");
            }
        }
}
// (B,N,T,D)
void print_data2(bf16_t *data, int B, int T, int N, int D, std::string name)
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
                    printf("%.4g ", bf16_to_float(data[i * T * D + j + off]));
                printf("\n");
            }
        }
}
// num
void compare_data(bf16_t *d1, bf16_t *d2, int num, const char *name)
{
    float sum = 0.0f;
    for (int i = 0; i < num; i++)
    {
        float diff = fabs(bf16_to_float(d1[i]) - bf16_to_float(d2[i]));
        sum += diff;
    }
    printf("==== '%s': %f, %f\n", name, sum, sum / num);
}

int main()
{
    char s[41] = "========================================";
    const int B = 1;
    const int T0 = 36;
    const int T1 = 36;
    const int T2 = 1;
    const int D = 64;
    const int A = 14;
    const int K = 2;

    const int num_cs0 = B * T0 * D;
    const int num_q0 = B * T0 * A * D;
    const int num_k0 = B * T0 * K * D;
    static bf16_t rope_cos[num_cs0];
    static bf16_t rope_sin[num_cs0];
    static bf16_t q_proj[num_q0];
    static bf16_t q_states[num_q0];
    static bf16_t q_golden[num_q0];
    static bf16_t k_proj[num_k0];
    static bf16_t k_states[num_k0];
    static bf16_t k_golden[num_k0];
    int T, num_cs, num_q, num_k;

    T = T1;
    num_cs = B * T * D;
    num_q = B * T * A * D;
    num_k = B * T * K * D;
    memcpy(rope_cos, BF16_00_00_attention_rope_cos, 2 * num_cs);
    memcpy(rope_sin, BF16_00_00_attention_rope_sin, 2 * num_cs);
    memcpy(q_proj, BF16_00_00_attention_q_projection, 2 * num_q);
    memcpy(k_proj, BF16_00_00_attention_k_projection, 2 * num_k);
    memcpy(q_golden, BF16_00_00_attention_q_after_rope, 2 * num_q);
    memcpy(k_golden, BF16_00_00_attention_k_after_rope, 2 * num_k);
    qwen25_rope_bf16(q_proj, k_proj, rope_cos, rope_sin, q_states, k_states, B, T);
    printf("\n\n%s\nBF16_00_00:\n", s);
    print_data2(q_states, 1, 1, A, D, "rope_q");
    print_data2(q_golden, 1, 1, A, D, "rope_q");
    compare_data(q_states, q_golden, num_q, "rope_q");
    print_data2(k_states, 1, 1, K, D, "rope_k");
    print_data2(k_golden, 1, 1, K, D, "rope_k");
    compare_data(k_states, k_golden, num_k, "rope_k");

    T = T2;
    num_cs = B * T * D;
    num_q = B * T * A * D;
    num_k = B * T * K * D;
    memcpy(rope_cos, BF16_07_00_attention_rope_cos, 2 * num_cs);
    memcpy(rope_sin, BF16_07_00_attention_rope_sin, 2 * num_cs);
    memcpy(q_proj, BF16_07_00_attention_q_projection, 2 * num_q);
    memcpy(k_proj, BF16_07_00_attention_k_projection, 2 * num_k);
    memcpy(q_golden, BF16_07_00_attention_q_after_rope, 2 * num_q);
    memcpy(k_golden, BF16_07_00_attention_k_after_rope, 2 * num_k);
    qwen25_rope_bf16(q_proj, k_proj, rope_cos, rope_sin, q_states, k_states, B, T);
    printf("\n\n%s\nBF16_07_00:\n", s);
    print_data2(q_states, 1, 1, A, D, "rope_q");
    print_data2(q_golden, 1, 1, A, D, "rope_q");
    compare_data(q_states, q_golden, num_q, "rope_q");
    print_data2(k_states, 1, 1, K, D, "rope_k");
    print_data2(k_golden, 1, 1, K, D, "rope_k");
    compare_data(k_states, k_golden, num_k, "rope_k");

    printf("\n\n%s\n", s);
    printf("Test completed.\n");

    return 0;
}
