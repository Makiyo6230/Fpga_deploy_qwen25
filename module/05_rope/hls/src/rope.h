#include <stdint.h>

#include <ap_int.h>
#include <hls_math.h>

typedef ap_uint<16> bf16_t;

static float bf16_to_float(bf16_t value)
{
    union
    {
        uint32_t u;
        float f;
    } bits;
    bits.u = ((uint32_t)value) << 16;
    return bits.f;
}

static bf16_t float_to_bf16(float value)
{
    union
    {
        uint32_t u;
        float f;
    } bits;
    bits.f = value;
    uint32_t lsb = (bits.u >> 16) & 1U;
    uint32_t rounded = bits.u + 0x7FFFU + lsb;
    return (bf16_t)(rounded >> 16);
}

void qwen25_rope_bf16(
    const bf16_t *q_proj,
    const bf16_t *k_proj,
    const bf16_t *rope_cos,
    const bf16_t *rope_sin,
    bf16_t *q_states,
    bf16_t *k_states,
    int B, int T);
