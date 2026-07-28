// Module 10: framework-free fp32 attention output projection reference.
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
    auto x = read_bin(dir + "/x.bin", static_cast<size_t>(t) * h);
    auto weight = read_bin(dir + "/W.bin", static_cast<size_t>(h) * h);
    auto reference = read_bin(dir + "/y_ref_fp32.bin", static_cast<size_t>(t) * h);
    std::vector<float> output(static_cast<size_t>(t) * h);

    for (int row = 0; row < t; ++row) {
        for (int out = 0; out < h; ++out) {
            float acc = 0.0f;
            for (int in = 0; in < h; ++in) {
                acc += x[static_cast<size_t>(row) * h + in] *
                       weight[static_cast<size_t>(out) * h + in];
            }
            output[static_cast<size_t>(row) * h + out] = acc;
        }
    }

    double max_abs = 0.0, mean_abs = 0.0;
    for (size_t index = 0; index < output.size(); ++index) {
        const double diff = std::fabs(static_cast<double>(output[index]) - reference[index]);
        if (diff > max_abs) max_abs = diff;
        mean_abs += diff;
    }
    mean_abs /= output.size();
    const bool ok = max_abs < 1e-3;
    std::printf("[cpp] max_abs=%.6e mean_abs=%.6e -> %s\n",
                max_abs, mean_abs, ok ? "PASS" : "FAIL");
    std::ofstream stream(dir + "/y_cpp_fp32.bin", std::ios::binary);
    stream.write(reinterpret_cast<const char*>(output.data()),
                 static_cast<std::streamsize>(output.size() * sizeof(float)));
    return ok ? 0 : 1;
}
