#include "hls_half.h"

#define MAX_D 64
#define MAX_T 1
#define MAX_CL 64

void m8_attn_D64(
    half *attn_output, half *attn_weights,
    half *in_q, half *in_k, half *in_v,
    int B, int T, int K, int G, int CL);
