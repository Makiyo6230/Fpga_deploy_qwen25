// =====================================================================
// C testbench for Module 13 (SwiGLU MLP).
//
// Reads raw float32 .bin from DATA_DIR, runs swiglu_mlp(), and compares
// every stage against its golden, following the project verification
// guide, sections 18 and 23:
//     gate      <-> gold_gate.bin      (mlp_gate_projection)
//     up        <-> gold_up.bin        (mlp_up_projection)
//     silu_gate <-> gold_silu.bin      (mlp_silu_gate_activation)
//     mid       <-> gold_mid.bin       (mlp_silu_gate_times_up)
//     out       <-> gold_out.bin       (mlp_module_output)
//
// Pass criterion: numpy-style allclose(atol=1e-2, rtol=1e-2).
// Returns 0 on success, 1 on failure (Vitis HLS csim reads this).
//
// DATA_DIR defaults to data/ relative to the HLS directory. Override from
// Tcl/GUI with -cflags "-DDATA_DIR=\"/your/path/to/data/\"".
// =====================================================================
#include "swiglu_mlp.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

#ifndef DATA_DIR
#define DATA_DIR "data/"
#endif

static const float ATOL = 1e-2f;
static const float RTOL = 1e-2f;

// read exactly `count` elements from DATA_DIR/name; type comes from the pointer
template <typename Tp>
static void read_bin(const char* name, Tp* buf, size_t count) {
    std::string path = std::string(DATA_DIR) + name;
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) {
        std::printf("[ERROR] cannot open %s\n", path.c_str());
        std::exit(2);
    }
    size_t got = std::fread(buf, sizeof(Tp), count, f);
    std::fclose(f);
    if (got != count) {
        std::printf("[ERROR] %s: read %zu floats, expected %zu\n",
                    name, got, count);
        std::exit(2);
    }
}

// compare got vs gold: report max_abs / mean_abs / cosine, return allclose
static bool compare(const char* tag, const float* got, const float* gold,
                    size_t n) {
    double max_abs = 0.0, sum_abs = 0.0;
    double dot = 0.0, ng = 0.0, nf = 0.0;
    size_t n_fail = 0;
    for (size_t i = 0; i < n; i++) {
        // Take the difference in double: the ruler must be finer than what
        // it measures, otherwise the error itself gets rounded a second
        // time and the measurement is meaningless.
        double d = (double)got[i] - (double)gold[i];
        double ad = std::fabs(d);
        if (ad > max_abs) max_abs = ad;
        sum_abs += ad;
        // numpy allclose criterion: |diff| <= atol + rtol*|gold|
        if (ad > (double)ATOL + (double)RTOL * std::fabs((double)gold[i]))
            n_fail++;
        dot += (double)got[i] * (double)gold[i];
        ng += (double)gold[i] * (double)gold[i];
        nf += (double)got[i] * (double)got[i];
    }
    double denom = std::sqrt(ng) * std::sqrt(nf);
    double cosine = (denom != 0.0) ? dot / denom : 1.0;
    bool ok = (n_fail == 0);
    std::printf("  [%-9s] shape=%zu  max_abs=%.4e  mean_abs=%.4e  "
                "cosine=%.6f  fail=%zu/%zu  %s\n",
                tag, n, max_abs, sum_abs / n, cosine, n_fail, n,
                ok ? "PASS" : "FAIL");
    return ok;
}

int main() {
    const size_t NxH = (size_t)T * H;   // 36 * 896
    const size_t NxI = (size_t)T * I;   // 36 * 4864
    const size_t WgH = (size_t)I * H;   // gate/up weights
    const size_t WdH = (size_t)H * I;   // down weight

    // ---- inputs / weights: fp16 in DDR now ----
    std::vector<half_t> x(NxH), w_gate(WgH), w_up(WgH), w_down(WdH);
    read_bin("x.bin", x.data(), NxH);
    read_bin("w_gate.bin", w_gate.data(), WgH);
    read_bin("w_up.bin", w_up.data(), WgH);
    read_bin("w_down.bin", w_down.data(), WdH);

    // ---- goldens ----
    std::vector<float> gold_out(NxH);
    read_bin("gold_out.bin", gold_out.data(), NxH);
#ifdef DUMP_INTERMEDIATE
    std::vector<float> gold_gate(NxI), gold_up(NxI), gold_silu(NxI), gold_mid(NxI);
    read_bin("gold_gate.bin", gold_gate.data(), NxI);
    read_bin("gold_up.bin", gold_up.data(), NxI);
    read_bin("gold_silu.bin", gold_silu.data(), NxI);
    read_bin("gold_mid.bin", gold_mid.data(), NxI);
#endif

    // ---- DUT outputs ----
    std::vector<float> out(NxH);
#ifdef DUMP_INTERMEDIATE
    std::vector<float> gate(NxI), up(NxI), silu_gate(NxI), mid(NxI);
#endif

    // The input and weight ports are 512-bit wide (WideH = 32 fp16), so each
    // AXI beat moves 64 B. WideH has the same layout as a flat fp16 array,
    // so a plain cast is all that is needed.
    swiglu_mlp(reinterpret_cast<const WideH *>(x.data()),
               reinterpret_cast<const WideH *>(w_gate.data()),
               reinterpret_cast<const WideH *>(w_up.data()),
               reinterpret_cast<const WideH *>(w_down.data()),
#ifdef DUMP_INTERMEDIATE
               gate.data(), up.data(), silu_gate.data(), mid.data(),
#endif
               out.data());

    // ---- stage-by-stage comparison ----
    std::printf("Module 13 SwiGLU MLP  (T=%d, H=%d, I=%d)\n", T, H, I);
    bool ok = true;
#ifdef DUMP_INTERMEDIATE
    ok &= compare("gate", gate.data(), gold_gate.data(), NxI);
    ok &= compare("up", up.data(), gold_up.data(), NxI);
    ok &= compare("silu", silu_gate.data(), gold_silu.data(), NxI);
    ok &= compare("mid", mid.data(), gold_mid.data(), NxI);
#else
    std::printf("  (intermediate taps compiled out; rebuild with "
                "-DDUMP_INTERMEDIATE for stage-by-stage checks)\n");
#endif
    ok &= compare("out", out.data(), gold_out.data(), NxH);

    std::printf("\n==== %s ====\n", ok ? "ALL STAGES PASS" : "SOME STAGE FAILED");
    return ok ? 0 : 1;
}
