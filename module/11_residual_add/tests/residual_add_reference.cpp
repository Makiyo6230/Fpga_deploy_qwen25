// Module 11: framework-free fp32 attention residual add reference.
#include <cmath>
#include <cstdio>
#include <fstream>
#include <string>
#include <vector>

static std::vector<float> read_bin(const std::string& path, size_t count) {
    std::ifstream stream(path, std::ios::binary);
    if (!stream) { std::fprintf(stderr, "ERROR: open %s\n", path.c_str()); std::exit(2); }
    std::vector<float> values(count);
    stream.read(reinterpret_cast<char*>(values.data()),
                static_cast<std::streamsize>(count * sizeof(float)));
    if (static_cast<size_t>(stream.gcount()) != count * sizeof(float)) {
        std::fprintf(stderr, "ERROR: short read %s\n", path.c_str()); std::exit(2);
    }
    return values;
}

int main(int argc, char** argv) {
    const std::string dir = argc > 1 ? argv[1] : "out";
    int t, h;
    { std::ifstream dims(dir + "/dims.txt"); if (!(dims >> t >> h)) return 2; }
    const size_t count = static_cast<size_t>(t) * h;
    auto residual = read_bin(dir + "/residual.bin", count);
    auto attention = read_bin(dir + "/attention.bin", count);
    auto reference = read_bin(dir + "/y_ref_fp32.bin", count);
    std::vector<float> output(count);
    double max_abs = 0.0, mean_abs = 0.0;
    for (size_t i = 0; i < count; ++i) {
        output[i] = residual[i] + attention[i];
        const double diff = std::fabs(static_cast<double>(output[i]) - reference[i]);
        if (diff > max_abs) max_abs = diff;
        mean_abs += diff;
    }
    mean_abs /= count;
    const bool ok = max_abs < 1e-6;
    std::printf("[cpp] max_abs=%.6e mean_abs=%.6e -> %s\n",
                max_abs, mean_abs, ok ? "PASS" : "FAIL");
    std::ofstream stream(dir + "/y_cpp_fp32.bin", std::ios::binary);
    stream.write(reinterpret_cast<const char*>(output.data()),
                 static_cast<std::streamsize>(count * sizeof(float)));
    return ok ? 0 : 1;
}
