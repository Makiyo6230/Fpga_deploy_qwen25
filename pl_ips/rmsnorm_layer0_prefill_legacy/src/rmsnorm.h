#ifndef RMSNORM_LAYER0_PREFILL_H
#define RMSNORM_LAYER0_PREFILL_H

#include <ap_int.h>

static const int RMSNORM_SEQ_LEN = 36;
static const int RMSNORM_HIDDEN_SIZE = 896;
static const int RMSNORM_ELEMENTS = RMSNORM_SEQ_LEN * RMSNORM_HIDDEN_SIZE;

typedef ap_uint<16> bf16_t;

/*
 * Function: rmsnorm_layer0_prefill
 * Input:
 *   - input: layer 0 prefill hidden states, shape [36, 896], BF16 bits.
 *   - weight: RMSNorm scale vector, shape [896], BF16 bits.
 *   - eps: small positive value used to avoid division by zero.
 * Output:
 *   - output: normalized hidden states, shape [36, 896], BF16 bits.
 * Operation:
 *   - For each token, compute rms = sqrt(mean(input^2) + eps), then output = input / rms * weight.
 * LLM inference role:
 *   - This is the first normalization before self-attention in transformer layer 0 during prefill.
 * Previous connection:
 *   - Receives transformer_block_input from the golden trace.
 * Next connection:
 *   - Feeds the normalized activations to Q/K/V projection in the full transformer block.
 */
void rmsnorm_layer0_prefill(
    const bf16_t input[RMSNORM_ELEMENTS],
    const bf16_t weight[RMSNORM_HIDDEN_SIZE],
    bf16_t output[RMSNORM_ELEMENTS],
    float eps
);

#endif
