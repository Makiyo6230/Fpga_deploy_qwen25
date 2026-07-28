#include "residual_add_kernel.hpp"

#define HLS_STRINGIFY_IMPL(x) #x
#define HLS_STRINGIFY(x) HLS_STRINGIFY_IMPL(x)
#define HLS_PRAGMA(x) _Pragma(HLS_STRINGIFY(x))

void attention_residual_add(
    const data_t* residual,
    const data_t* attention,
    data_t* output,
    int T) {
    HLS_PRAGMA(HLS INTERFACE m_axi port=residual offset=slave bundle=gmem0 depth=RESIDUAL_DEPTH)
    HLS_PRAGMA(HLS INTERFACE m_axi port=attention offset=slave bundle=gmem1 depth=RESIDUAL_DEPTH)
    HLS_PRAGMA(HLS INTERFACE m_axi port=output offset=slave bundle=gmem2 depth=RESIDUAL_DEPTH)
#pragma HLS INTERFACE s_axilite port=residual bundle=control
#pragma HLS INTERFACE s_axilite port=attention bundle=control
#pragma HLS INTERFACE s_axilite port=output bundle=control
#pragma HLS INTERFACE s_axilite port=T bundle=control
#pragma HLS INTERFACE s_axilite port=return bundle=control

    const int count = T * H;
add_loop:
    for (int index = 0; index < count; ++index) {
#pragma HLS PIPELINE II=1
#pragma HLS LOOP_TRIPCOUNT min=1 max=DEPTH
        const float residual_f32 = bf16_to_float(residual[index]);
        const float attention_f32 = bf16_to_float(attention[index]);
        output[index] = float_to_bf16(residual_f32 + attention_f32);
    }
}
