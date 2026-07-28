// Module 4: Q/K/V Linear projection — HLS kernel (synthesizable).
//
// y[t][o] = sum_h x[t][h] * W[o][h] + b[o]   for q/k/v.
//
// This file compiles two ways:
//   * plain g++  (pragmas ignored) -> fast C simulation against the reference
//   * Vitis HLS  (pragmas active)  -> synthesis / cosim
//
// Design notes for bring-up (correctness first, tune later):
//   * m_axi interfaces for the big buffers, s_axilite for scalars/control.
//   * One reusable inner-product engine `linear_layer`, instantiated for q/k/v.
//   * fp32 accumulator; the H-loop is the pipeline target (II=1 goal).
//   * Weight reuse across T is left to the burst/cache; a later revision can
//     block over T to raise weight reuse and add compute parallelism.

#include "qkv_kernel.hpp"

#define HLS_STRINGIFY_IMPL(x) #x
#define HLS_STRINGIFY(x) HLS_STRINGIFY_IMPL(x)
#define HLS_PRAGMA(x) _Pragma(HLS_STRINGIFY(x))

// Compute y[T,OUT] = x[T,H] @ W[OUT,H]^T + b[OUT].
// Four output channels share each input load. Per-channel fp32 accumulation
// order is unchanged; throughput rises because each mac pass advances OUT_PAR
// independent dot products (same strategy as module10).
static void linear_layer(
    const data_t* x,      // [T, H]
    const data_t* W,      // [OUT, H]
    const data_t* b,      // [OUT]
    data_t* y,            // [T, OUT]
    int T, int OUT) {
row_loop:
    for (int t = 0; t < T; ++t) {
#pragma HLS LOOP_TRIPCOUNT min = 1 max = T_MAX
    out_tile_loop:
        for (int o = 0; o < OUT; o += OUT_PAR) {
#pragma HLS LOOP_TRIPCOUNT min = 1 max = Q_OUT / OUT_PAR
            acc_t acc0 = 0;
            acc_t acc1 = 0;
            acc_t acc2 = 0;
            acc_t acc3 = 0;
        mac_loop:
            for (int h = 0; h < H; ++h) {
#pragma HLS PIPELINE II = 1
                const acc_t value = bf16_to_float(x[t * H + h]);
                acc0 += value * bf16_to_float(W[(o + 0) * H + h]);
                acc1 += value * bf16_to_float(W[(o + 1) * H + h]);
                acc2 += value * bf16_to_float(W[(o + 2) * H + h]);
                acc3 += value * bf16_to_float(W[(o + 3) * H + h]);
            }
            y[t * OUT + o + 0] =
                float_to_bf16(acc0 + bf16_to_float(b[o + 0]));
            y[t * OUT + o + 1] =
                float_to_bf16(acc1 + bf16_to_float(b[o + 1]));
            y[t * OUT + o + 2] =
                float_to_bf16(acc2 + bf16_to_float(b[o + 2]));
            y[t * OUT + o + 3] =
                float_to_bf16(acc3 + bf16_to_float(b[o + 3]));
        }
    }
}

void qkv_proj(
    const data_t* x,
    const data_t* Wq, const data_t* bq,
    const data_t* Wk, const data_t* bk,
    const data_t* Wv, const data_t* bv,
    data_t* q, data_t* k, data_t* v,
    int T) {
    // ---- Interfaces (ignored by g++, honored by Vitis HLS) ----
    HLS_PRAGMA(HLS INTERFACE m_axi port = x  offset = slave bundle = gmem0 depth = QKV_X_DEPTH)
    HLS_PRAGMA(HLS INTERFACE m_axi port = Wq offset = slave bundle = gmem1 depth = QKV_WQ_DEPTH)
    HLS_PRAGMA(HLS INTERFACE m_axi port = Wk offset = slave bundle = gmem1 depth = QKV_WK_DEPTH)
    HLS_PRAGMA(HLS INTERFACE m_axi port = Wv offset = slave bundle = gmem1 depth = QKV_WV_DEPTH)
    HLS_PRAGMA(HLS INTERFACE m_axi port = bq offset = slave bundle = gmem2 depth = QKV_BQ_DEPTH)
    HLS_PRAGMA(HLS INTERFACE m_axi port = bk offset = slave bundle = gmem2 depth = QKV_BK_DEPTH)
    HLS_PRAGMA(HLS INTERFACE m_axi port = bv offset = slave bundle = gmem2 depth = QKV_BV_DEPTH)
    HLS_PRAGMA(HLS INTERFACE m_axi port = q  offset = slave bundle = gmem3 depth = QKV_Q_DEPTH)
    HLS_PRAGMA(HLS INTERFACE m_axi port = k  offset = slave bundle = gmem3 depth = QKV_K_DEPTH)
    HLS_PRAGMA(HLS INTERFACE m_axi port = v  offset = slave bundle = gmem3 depth = QKV_V_DEPTH)
#pragma HLS INTERFACE s_axilite port = x  bundle = control
#pragma HLS INTERFACE s_axilite port = Wq bundle = control
#pragma HLS INTERFACE s_axilite port = bq bundle = control
#pragma HLS INTERFACE s_axilite port = Wk bundle = control
#pragma HLS INTERFACE s_axilite port = bk bundle = control
#pragma HLS INTERFACE s_axilite port = Wv bundle = control
#pragma HLS INTERFACE s_axilite port = bv bundle = control
#pragma HLS INTERFACE s_axilite port = q  bundle = control
#pragma HLS INTERFACE s_axilite port = k  bundle = control
#pragma HLS INTERFACE s_axilite port = v  bundle = control
#pragma HLS INTERFACE s_axilite port = T  bundle = control
#pragma HLS INTERFACE s_axilite port = return bundle = control

    linear_layer(x, Wq, bq, q, T, Q_OUT);
    linear_layer(x, Wk, bk, k, T, K_OUT);
    linear_layer(x, Wv, bv, v, T, V_OUT);
}
