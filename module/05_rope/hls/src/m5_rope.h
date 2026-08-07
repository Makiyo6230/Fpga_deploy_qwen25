#include "hls_half.h"

#define MAX_A 14
#define MAX_K 2
#define MAX_D 64
#define MAX_DH 32

void m5_rope_D64(
    half *q_states, half *k_states,
    half *q_proj, half *k_proj,
    half *rope_cos, half *rope_sin,
    int B, int T, int A, int K);
