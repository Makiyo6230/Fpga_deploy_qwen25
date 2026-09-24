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

void qwen25_attn_bf16(
    const bf16_t *in_q,
    const bf16_t *in_k,
    const bf16_t *in_v,
    bf16_t *attn_output,
    bf16_t *attn_weights,
    int B,
    int T,
    int CL,
    int causal,
    const bf16_t *pl_k_cache,
    const bf16_t *pl_v_cache,
    int layer_id,
    int cache_stride,
    int use_pl_kv);
