#include "rmsnorm.h"

#include <hls_math.h>

/*
 * Function: bf16_to_float
 * Input:
 *   - value: one BF16 value stored as an ap_uint<16> bit pattern.
 * Output:
 *   - Returns the corresponding float32 value.
 * Operation:
 *   - Expands BF16 to float32 by placing the BF16 bits in the high half of the float32 word.
 * LLM inference role:
 *   - Converts BF16 trace data and RMSNorm weights into the internal compute type.
 * Previous connection:
 *   - Receives BF16 values from the input/weight AXI memory ports.
 * Next connection:
 *   - Feeds RMSNorm sum-of-squares and scale multiplication.
 */
static float bf16_to_float(bf16_t value) {
    union {
        unsigned int bits;
        float number;
    } converter;
    converter.bits = static_cast<unsigned int>(value) << 16;
    return converter.number;
}

/*
 * Function: float_to_bf16
 * Input:
 *   - value: one float32 RMSNorm result.
 * Output:
 *   - Returns the rounded BF16 bit pattern.
 * Operation:
 *   - Rounds float32 to BF16 by adding the BF16 rounding bias before truncation.
 * LLM inference role:
 *   - Restores the module output to the BF16 boundary used by golden traces and HLS test data.
 * Previous connection:
 *   - Receives normalized float32 values from RMSNorm compute.
 * Next connection:
 *   - Writes BF16 values to the output AXI memory port.
 */
static bf16_t float_to_bf16(float value) {
    union {
        float number;
        unsigned int bits;
    } converter;
    converter.number = value;

    const unsigned int lsb = (converter.bits >> 16) & 1U;
    const unsigned int rounded = converter.bits + 0x7FFFU + lsb;
    return static_cast<bf16_t>(rounded >> 16);
}

/*
 * Function: rmsnorm_layer0_prefill
 * Input:
 *   - input: layer 0 prefill hidden states, shape [36, 896], BF16 bits.
 *   - weight: RMSNorm scale vector, shape [896], BF16 bits.
 *   - eps: numerical epsilon.
 * Output:
 *   - output: normalized states, shape [36, 896], BF16 bits.
 * Operation:
 *   - For each token, computes sum(input^2), inverse RMS, then scales by the RMSNorm weight.
 * LLM inference role:
 *   - Normalizes the layer input before attention in the prefill stage.
 * Previous connection:
 *   - Receives layer 0 transformer block input.
 * Next connection:
 *   - Feeds the Q/K/V projection stage in the full block flow.
 */
void rmsnorm_layer0_prefill(
    const bf16_t input[RMSNORM_ELEMENTS],
    const bf16_t weight[RMSNORM_HIDDEN_SIZE],
    bf16_t output[RMSNORM_ELEMENTS],
    float eps
) {
#pragma HLS INTERFACE m_axi port=input offset=slave bundle=gmem0 depth=32256
#pragma HLS INTERFACE m_axi port=weight offset=slave bundle=gmem1 depth=896
#pragma HLS INTERFACE m_axi port=output offset=slave bundle=gmem2 depth=32256
#pragma HLS INTERFACE s_axilite port=input bundle=control
#pragma HLS INTERFACE s_axilite port=weight bundle=control
#pragma HLS INTERFACE s_axilite port=output bundle=control
#pragma HLS INTERFACE s_axilite port=eps bundle=control
#pragma HLS INTERFACE s_axilite port=return bundle=control

    static const int PARTIAL_SUM_COUNT = 16;

    float weight_buffer[RMSNORM_HIDDEN_SIZE];
    float token_buffer[RMSNORM_HIDDEN_SIZE];

    load_weight_loop:
    for (int hidden = 0; hidden < RMSNORM_HIDDEN_SIZE; ++hidden) {
#pragma HLS LOOP_TRIPCOUNT min=896 max=896
#pragma HLS PIPELINE II=1
        weight_buffer[hidden] = bf16_to_float(weight[hidden]);
    }

    token_loop:
    for (int token = 0; token < RMSNORM_SEQ_LEN; ++token) {
#pragma HLS LOOP_TRIPCOUNT min=36 max=36
        float partial_sum[PARTIAL_SUM_COUNT];
#pragma HLS ARRAY_PARTITION variable=partial_sum complete dim=1

        init_partial_sum_loop:
        for (int lane = 0; lane < PARTIAL_SUM_COUNT; ++lane) {
#pragma HLS UNROLL
            partial_sum[lane] = 0.0f;
        }

        load_sum_loop:
        for (int hidden = 0; hidden < RMSNORM_HIDDEN_SIZE; ++hidden) {
#pragma HLS LOOP_TRIPCOUNT min=896 max=896
#pragma HLS PIPELINE II=1
            const int index = token * RMSNORM_HIDDEN_SIZE + hidden;
            const float value = bf16_to_float(input[index]);
            const int lane = hidden & (PARTIAL_SUM_COUNT - 1);
            token_buffer[hidden] = value;
            partial_sum[lane] += value * value;
        }

        float sumsq = 0.0f;
        reduce_sum_loop:
        for (int lane = 0; lane < PARTIAL_SUM_COUNT; ++lane) {
#pragma HLS UNROLL
            sumsq += partial_sum[lane];
        }

        const float variance = sumsq / static_cast<float>(RMSNORM_HIDDEN_SIZE);
        const float inv_rms = 1.0f / hls::sqrtf(variance + eps);

        norm_loop:
        for (int hidden = 0; hidden < RMSNORM_HIDDEN_SIZE; ++hidden) {
#pragma HLS LOOP_TRIPCOUNT min=896 max=896
#pragma HLS PIPELINE II=1
            const int index = token * RMSNORM_HIDDEN_SIZE + hidden;
            const float input_value = token_buffer[hidden];
            const float weight_value = weight_buffer[hidden];
            output[index] = float_to_bf16(input_value * inv_rms * weight_value);
        }
    }
}
