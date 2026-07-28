#ifndef ATTENTION_OUTPUT_KERNEL_HPP
#define ATTENTION_OUTPUT_KERNEL_HPP

#include <stdint.h>

#ifndef ATTN_OUT_H
#define ATTN_OUT_H 896
#endif
#ifndef ATTN_OUT_T_MAX
#define ATTN_OUT_T_MAX 64
#endif
#ifndef ATTN_OUT_X_DEPTH
#define ATTN_OUT_X_DEPTH (ATTN_OUT_T_MAX * ATTN_OUT_H)
#endif
#ifndef ATTN_OUT_W_DEPTH
#define ATTN_OUT_W_DEPTH (ATTN_OUT_H * ATTN_OUT_H)
#endif
#ifndef ATTN_OUT_Y_DEPTH
#define ATTN_OUT_Y_DEPTH (ATTN_OUT_T_MAX * ATTN_OUT_H)
#endif
#ifndef ATTN_OUT_PAR
#define ATTN_OUT_PAR 4
#endif

constexpr int H = ATTN_OUT_H;
constexpr int T_MAX = ATTN_OUT_T_MAX;
constexpr int OUT_PAR = ATTN_OUT_PAR;
static_assert(OUT_PAR == 4, "optimized kernel currently requires OUT_PAR=4");
static_assert(H % OUT_PAR == 0, "H must be divisible by OUT_PAR");
typedef uint16_t data_t;
typedef float acc_t;

static inline float bf16_to_float(data_t value) {
    union {
        uint32_t u;
        float f;
    } bits;
    bits.u = ((uint32_t)value) << 16;
    return bits.f;
}

static inline data_t float_to_bf16(float value) {
    union {
        float f;
        uint32_t u;
    } bits;
    bits.f = value;
    const uint32_t lsb = (bits.u >> 16) & 1U;
    const uint32_t rounded = bits.u + 0x7FFFU + lsb;
    return (data_t)(rounded >> 16);
}

void attention_output_projection(
    const data_t* x,
    const data_t* weight,
    data_t* y,
    int T);

#endif
