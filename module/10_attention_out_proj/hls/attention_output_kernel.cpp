#include "attention_output_kernel.hpp"

#define HLS_STRINGIFY_IMPL(x) #x
#define HLS_STRINGIFY(x) HLS_STRINGIFY_IMPL(x)
#define HLS_PRAGMA(x) _Pragma(HLS_STRINGIFY(x))

void attention_output_projection(
    const data_t* x,
    const data_t* weight,
    data_t* y,
    int T) {
    HLS_PRAGMA(HLS INTERFACE m_axi port=x offset=slave bundle=gmem0 depth=ATTN_OUT_X_DEPTH)
    HLS_PRAGMA(HLS INTERFACE m_axi port=weight offset=slave bundle=gmem1 depth=ATTN_OUT_W_DEPTH)
    HLS_PRAGMA(HLS INTERFACE m_axi port=y offset=slave bundle=gmem2 depth=ATTN_OUT_Y_DEPTH)
#pragma HLS INTERFACE s_axilite port=x bundle=control
#pragma HLS INTERFACE s_axilite port=weight bundle=control
#pragma HLS INTERFACE s_axilite port=y bundle=control
#pragma HLS INTERFACE s_axilite port=T bundle=control
#pragma HLS INTERFACE s_axilite port=return bundle=control

row_loop:
    for (int row = 0; row < T; ++row) {
#pragma HLS LOOP_TRIPCOUNT min=1 max=T_MAX
    output_tile_loop:
        for (int out = 0; out < H; out += OUT_PAR) {
            // Compute four output channels together. The fp32 accumulator
            // recurrence remains II=4, but each input value and loop pass
            // advances four independent dot products.
            acc_t acc0 = 0.0f;
            acc_t acc1 = 0.0f;
            acc_t acc2 = 0.0f;
            acc_t acc3 = 0.0f;
        input_loop:
            for (int in = 0; in < H; ++in) {
#pragma HLS PIPELINE II=1
                const acc_t value = bf16_to_float(x[row * H + in]);
                acc0 += value * bf16_to_float(weight[(out + 0) * H + in]);
                acc1 += value * bf16_to_float(weight[(out + 1) * H + in]);
                acc2 += value * bf16_to_float(weight[(out + 2) * H + in]);
                acc3 += value * bf16_to_float(weight[(out + 3) * H + in]);
            }
            y[row * H + out + 0] = float_to_bf16(acc0);
            y[row * H + out + 1] = float_to_bf16(acc1);
            y[row * H + out + 2] = float_to_bf16(acc2);
            y[row * H + out + 3] = float_to_bf16(acc3);
        }
    }
}
