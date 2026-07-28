#ifndef SWIGLU_MLP_H
#define SWIGLU_MLP_H

// =====================================================================
// Qwen2.5-0.5B  Module 13: SwiGLU MLP  (single Transformer layer)
//
// gate = x @ gate_proj.W^T          [T, I]
// up   = x @ up_proj.W^T            [T, I]
// mid  = silu(gate) * up            [T, I]
// out  = mid @ down_proj.W^T        [T, H]
//
// Qwen2's MLP has NO bias on gate/up/down.
// Weight layout (row-major, same as PyTorch nn.Linear.weight):
//   gate_proj.W : [I, H]   -> w_gate[j*H + k] = W_gate[j][k]
//   up_proj.W   : [I, H]   -> w_up  [j*H + k] = W_up  [j][k]
//   down_proj.W : [H, I]   -> w_down[i*I + j] = W_down[i][j]
//
// All buffers live in off-chip DDR and are reached through AXI master
// ports. The weights cannot fit in the ~4 MB of on-chip BRAM on the
// XCZU9EG, so they are streamed in row by row.
// =====================================================================

// ---- model / verification-case dimensions ----
// Fixed to the module-13 golden case:
//   00_prefill_full_prompt / layer_00_transformer_block, T = 36
#define T 36    // token count (prefill prompt length)
#define H 896   // hidden_size
#define I 4864  // intermediate_size

// Type used along the compute path: still fp32.
// "Low-precision storage, high-precision accumulate" is the standard
// hardware answer, so storage drops to fp16 while every multiply-add is
// still done in float, keeping the accumulation error from growing.
typedef float data_t;

// =====================================================================
// STEP 4: fp16 storage
//
// Why it is worth doing:
//   DDR    weights drop from 52 MB to 26 MB, halving the load time.
//   Width  one 512-bit beat now carries 32 values instead of 16.
//
// Why it costs almost no accuracy (measured):
//   Converting the x / mid activations to fp16 is EXACTLY lossless -- the
//   golden trace is itself stored as fp16, so holding it in fp32 was pure
//   waste. The weights are originally BF16 (7 mantissa bits) while fp16
//   has 10, which is more than enough over the measured range of +-0.5;
//   the relative error is about 5e-6.
//
// Why hand-rolled instead of Xilinx's half:
//   half needs a proprietary header that a plain g++ cannot compile, which
//   would break the local run_golden_check.ps1 loop that finishes in
//   seconds.
// =====================================================================

typedef unsigned short half_t;  // carries the fp16 bit pattern

// fp16 -> fp32.
// Subnormals (|x| < 6.1e-5) are treated as zero: measured, only 0.23~0.29%
// of the weights fall in that range and flushing them costs at most 6.08e-5,
// while it saves the converter from needing a variable-shift normalization
// loop -- much cheaper in hardware. The export script flushes the same way,
// so both sides stay bit-identical.
static inline float h2f(half_t h) {
    unsigned int s = (unsigned int)(h & 0x8000u) << 16;  // sign
    unsigned int e = (unsigned int)(h >> 10) & 0x1Fu;    // exponent
    unsigned int m = (unsigned int)(h & 0x03FFu);        // mantissa
    unsigned int bits;
    if (e == 0u) {
        bits = s;  // +-0, plus the flushed subnormals
    } else if (e == 31u) {
        bits = s | 0x7F800000u | (m << 13);  // Inf / NaN
    } else {
        bits = s | ((e + 112u) << 23) | (m << 13);  // exponent bias 127-15
    }
    union {
        unsigned int u;
        float f;
    } c;
    c.u = bits;
    return c.f;
}

// fp32 -> fp16, round to nearest; saturates to Inf on overflow, flushes to
// zero on underflow.
static inline half_t f2h(float x) {
    union {
        float f;
        unsigned int u;
    } c;
    c.f = x;
    unsigned int u = c.u;
    unsigned int s = (u >> 16) & 0x8000u;
    int e = (int)((u >> 23) & 0xFFu) - 127 + 15;
    unsigned int m = u & 0x7FFFFFu;
    if (e >= 31) return (half_t)(s | 0x7C00u);  // overflow -> +-Inf
    if (e <= 0) return (half_t)s;               // underflow -> +-0
    unsigned int mm = m >> 13;
    if (m & 0x1000u) mm++;  // round to nearest
    if (mm == 0x400u) {     // rounding overflowed the mantissa
        mm = 0;
        e++;
        if (e >= 31) return (half_t)(s | 0x7C00u);
    }
    return (half_t)(s | ((unsigned int)e << 10) | mm);
}

// ---- wide word for the AXI ports (STEP 3, doubled in STEP 4 by fp16) ----
// Vitis HLS 2021.1 does not support automatic port widening in the Vivado IP
// flow -- both the max_widen_bitwidth pragma and config_interface were tried
// and the report kept saying "Data Width 32 -> 32". So the ports are widened
// by hand: HLS derives the port width from the parameter type, and this
// struct is exactly 512 bits, so one beat moves 64 bytes instead of 4.
//
// Deliberately an array of half_t rather than ap_uint<512>, so the header
// still compiles under a plain g++ and the local check keeps working.
// The layout matches a flat fp16 array, so callers just cast their pointer.
#define WIDE_N 32  // fp16 values per 512-bit word; divides H(896) and I(4864)

struct WideH {
    half_t v[WIDE_N];
};

// ---- DUMP_INTERMEDIATE: stage-by-stage verification taps ----
// Defining it exposes the four intermediates so the testbench can compare
// every stage against its golden (as the verification guide asks for).
// Leaving it undefined -- the default, and what synthesis uses -- drops those
// four AXI ports entirely: the writes are strided (stride I), so they burst
// badly, and the PS then only has to program 5 addresses instead of 9.
// run_golden_check.ps1 defines it; the Vitis project does not.

// Every pointer below addresses a buffer in DDR (AXI master).
// Input and weights are fp16; outputs stay fp32 so the testbench comparison
// logic and the golden files need no changes.
void swiglu_mlp(
    const WideH *x,       // in  : mlp_input_after_rmsnorm [T, H], T*H/32 words
    const WideH *w_gate,  // wgt : gate_proj.W [I, H], I*H/32 words
    const WideH *w_up,    // wgt : up_proj.W   [I, H], I*H/32 words
    const WideH *w_down,  // wgt : down_proj.W [H, I], H*I/32 words
#ifdef DUMP_INTERMEDIATE
    data_t *gate,         // out(dbg): mlp_gate_projection      [T, I]
    data_t *up,           // out(dbg): mlp_up_projection        [T, I]
    data_t *silu_gate,    // out(dbg): mlp_silu_gate_activation [T, I]
    data_t *mid,          // out(dbg): mlp_silu_gate_times_up   [T, I]
#endif
    data_t *out           // out : mlp_module_output            [T, H]
);

#endif  // SWIGLU_MLP_H
