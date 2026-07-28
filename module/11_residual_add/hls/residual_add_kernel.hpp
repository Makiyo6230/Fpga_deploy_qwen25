#ifndef RESIDUAL_ADD_KERNEL_HPP
#define RESIDUAL_ADD_KERNEL_HPP

#include <stdint.h>

#ifndef RESIDUAL_H
#define RESIDUAL_H 896
#endif
#ifndef RESIDUAL_T_MAX
#define RESIDUAL_T_MAX 64
#endif
#ifndef RESIDUAL_DEPTH
#define RESIDUAL_DEPTH (RESIDUAL_T_MAX * RESIDUAL_H)
#endif

constexpr int H = RESIDUAL_H;
constexpr int T_MAX = RESIDUAL_T_MAX;
constexpr int DEPTH = RESIDUAL_DEPTH;
typedef uint16_t data_t;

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

void attention_residual_add(
    const data_t* residual,
    const data_t* attention,
    data_t* output,
    int T);

#endif
