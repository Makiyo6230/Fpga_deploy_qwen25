#include <stdint.h>

#include "ap_int.h"
#include "hls_math.h"

#define QWEN25_RMSNORM_HIDDEN_SIZE 896

typedef ap_uint<16> bf16_t;

static float bf16_to_float(bf16_t value)
{
    union {
        uint32_t u;
        float f;
    } bits;
    bits.u = ((uint32_t)value) << 16;
    return bits.f;
}

static bf16_t float_to_bf16(float value)
{
    union {
        float f;
        uint32_t u;
    } bits;
    uint32_t lsb;
    uint32_t rounded;

    bits.f = value;
    lsb = (bits.u >> 16) & 1U;
    rounded = bits.u + 0x7FFFU + lsb;
    return (bf16_t)(rounded >> 16);
}

extern "C" void qwen25_rmsnorm_bf16(
    const bf16_t *input_r,
    const bf16_t *weight,
    bf16_t *output_r,
    int row_count,
    float eps)
{
#pragma HLS INTERFACE m_axi port=input_r offset=slave bundle=gmem0 max_read_burst_length=64
#pragma HLS INTERFACE m_axi port=weight offset=slave bundle=gmem1 depth=896 max_read_burst_length=64
#pragma HLS INTERFACE m_axi port=output_r offset=slave bundle=gmem2 max_write_burst_length=64
#pragma HLS INTERFACE s_axilite port=input_r bundle=control
#pragma HLS INTERFACE s_axilite port=weight bundle=control
#pragma HLS INTERFACE s_axilite port=output_r bundle=control
#pragma HLS INTERFACE s_axilite port=row_count bundle=control
#pragma HLS INTERFACE s_axilite port=eps bundle=control
#pragma HLS INTERFACE s_axilite port=return bundle=control

    if (row_count <= 0) {
        return;
    }

    for (int row = 0; row < row_count; ++row) {
        float sum_sq = 0.0f;

        for (int col = 0; col < QWEN25_RMSNORM_HIDDEN_SIZE; ++col) {
#pragma HLS PIPELINE II=1
            float x = bf16_to_float(input_r[row * QWEN25_RMSNORM_HIDDEN_SIZE + col]);
            sum_sq += x * x;
        }

        float inv_rms = 1.0f / hls::sqrtf((sum_sq / (float)QWEN25_RMSNORM_HIDDEN_SIZE) + eps);

        for (int col = 0; col < QWEN25_RMSNORM_HIDDEN_SIZE; ++col) {
#pragma HLS PIPELINE II=1
            int index = row * QWEN25_RMSNORM_HIDDEN_SIZE + col;
            float x = bf16_to_float(input_r[index]);
            float w = bf16_to_float(weight[col]);
            output_r[index] = float_to_bf16(x * inv_rms * w);
        }
    }
}
