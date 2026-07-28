// Module 4: Q/K/V Linear projection — C++ reference (fp32 accumulate).
//
// This is the "software golden" that the HLS kernel will later mirror.
// It reads flat fp32 little-endian .bin files produced by qkv_reference.py
// (--dump-bin) and computes:
//     y[t][o] = sum_h x[t][h] * W[o][h] + b[o]
// for q/k/v, then writes q_cpp_fp32.bin / k_cpp_fp32.bin / v_cpp_fp32.bin.
//
// Deliberately framework-free and simple (triple loop), so the memory-access
// pattern and accumulation order are explicit and portable to HLS.
//
// Build:  g++ -O2 -std=c++17 qkv_reference.cpp -o qkv_cpp
// Run:    ./qkv_cpp <bin_dir>        (default: out)

#include <cstdint>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

static std::vector<float> read_bin(const std::string& path, size_t expect) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        std::fprintf(stderr, "ERROR: cannot open %s\n", path.c_str());
        std::exit(1);
    }
    std::vector<float> buf(expect);
    f.read(reinterpret_cast<char*>(buf.data()),
           static_cast<std::streamsize>(expect * sizeof(float)));
    if (static_cast<size_t>(f.gcount()) != expect * sizeof(float)) {
        std::fprintf(stderr, "ERROR: %s short read (%zd of %zu floats)\n",
                     path.c_str(), f.gcount() / (long)sizeof(float), expect);
        std::exit(1);
    }
    return buf;
}

static void write_bin(const std::string& path, const std::vector<float>& v) {
    std::ofstream f(path, std::ios::binary);
    f.write(reinterpret_cast<const char*>(v.data()),
            static_cast<std::streamsize>(v.size() * sizeof(float)));
}

// y[T,OUT] = x[T,H] @ W[OUT,H]^T + b[OUT], fp32 accumulate.
static std::vector<float> linear(const std::vector<float>& x, int T, int H,
                                 const std::vector<float>& W,
                                 const std::vector<float>& b, int OUT) {
    std::vector<float> y(static_cast<size_t>(T) * OUT);
    for (int t = 0; t < T; ++t) {
        const float* xrow = &x[static_cast<size_t>(t) * H];
        for (int o = 0; o < OUT; ++o) {
            const float* wrow = &W[static_cast<size_t>(o) * H];
            float acc = 0.0f;  // fp32 accumulator
            for (int h = 0; h < H; ++h) acc += xrow[h] * wrow[h];
            y[static_cast<size_t>(t) * OUT + o] = acc + b[o];
        }
    }
    return y;
}

int main(int argc, char** argv) {
    std::string dir = (argc > 1) ? argv[1] : "out";
    auto p = [&](const std::string& n) { return dir + "/" + n; };

    // Read dims.txt: "T H Q_OUT K_OUT V_OUT"
    int T, H, QO, KO, VO;
    {
        std::ifstream f(p("dims.txt"));
        if (!f || !(f >> T >> H >> QO >> KO >> VO)) {
            std::fprintf(stderr, "ERROR: cannot read %s\n", p("dims.txt").c_str());
            return 1;
        }
    }
    std::printf("[dims] T=%d H=%d Q_OUT=%d K_OUT=%d V_OUT=%d\n", T, H, QO, KO, VO);

    auto x  = read_bin(p("x.bin"),  static_cast<size_t>(T) * H);
    auto Wq = read_bin(p("Wq.bin"), static_cast<size_t>(QO) * H);
    auto bq = read_bin(p("bq.bin"), static_cast<size_t>(QO));
    auto Wk = read_bin(p("Wk.bin"), static_cast<size_t>(KO) * H);
    auto bk = read_bin(p("bk.bin"), static_cast<size_t>(KO));
    auto Wv = read_bin(p("Wv.bin"), static_cast<size_t>(VO) * H);
    auto bv = read_bin(p("bv.bin"), static_cast<size_t>(VO));

    auto q = linear(x, T, H, Wq, bq, QO);
    auto k = linear(x, T, H, Wk, bk, KO);
    auto v = linear(x, T, H, Wv, bv, VO);

    write_bin(p("q_cpp_fp32.bin"), q);
    write_bin(p("k_cpp_fp32.bin"), k);
    write_bin(p("v_cpp_fp32.bin"), v);
    std::printf("[out] wrote q/k/v_cpp_fp32.bin to %s/\n", dir.c_str());
    return 0;
}
