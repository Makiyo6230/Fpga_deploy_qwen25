#include "../src/rmsnorm.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iostream>
#include <string>
#include <vector>

/*
 * Function: bf16_to_float
 * Input:
 *   - value: one BF16 output/golden value from the testbench buffers.
 * Output:
 *   - Returns float32 for metric calculation.
 * Operation:
 *   - Expands BF16 bits to float32 by shifting them into the high 16 bits.
 * LLM inference role:
 *   - Does not participate in inference; it makes BF16 simulation results readable for validation.
 * Previous connection:
 *   - Receives HLS output and golden BF16 values.
 * Next connection:
 *   - Feeds absolute/relative error calculations in main().
 */
static float bf16_to_float(bf16_t value) {
    union {
        std::uint32_t bits;
        float number;
    } converter;
    converter.bits = static_cast<std::uint32_t>(value) << 16;
    return converter.number;
}

/*
 * Function: read_binary
 * Input:
 *   - path: file path to a BF16 binary tensor.
 *   - count: expected number of BF16 elements.
 * Output:
 *   - data: destination buffer filled with ap_uint<16> BF16 values.
 *   - Returns true when the full tensor is read.
 * Operation:
 *   - Reads uint16 data from disk and copies each element into the HLS BF16 type.
 * LLM inference role:
 *   - Loads golden trace inputs/weights for C simulation.
 * Previous connection:
 *   - Reads files produced by prepare_rmsnorm_data.py.
 * Next connection:
 *   - Feeds read_from_candidates() and then rmsnorm_layer0_prefill().
 */
static bool read_binary(const std::string &path, bf16_t *data, std::size_t count) {
    std::ifstream file(path.c_str(), std::ios::binary);
    if (!file) {
        return false;
    }

    std::vector<std::uint16_t> temp(count);
    file.read(reinterpret_cast<char *>(&temp[0]), static_cast<std::streamsize>(count * sizeof(std::uint16_t)));
    if (static_cast<std::size_t>(file.gcount()) != count * sizeof(std::uint16_t)) {
        return false;
    }

    for (std::size_t index = 0; index < count; ++index) {
        data[index] = temp[index];
    }
    return true;
}

/*
 * Function: write_binary
 * Input:
 *   - path: output file path.
 *   - data: BF16 tensor produced by HLS C simulation.
 *   - count: number of BF16 elements to write.
 * Output:
 *   - Returns true when the output file is written successfully.
 * Operation:
 *   - Converts ap_uint<16> values to uint16 words and writes a raw BF16 binary file.
 * LLM inference role:
 *   - Does not run inference; it saves module output for offline comparison/debug.
 * Previous connection:
 *   - Receives output from rmsnorm_layer0_prefill().
 * Next connection:
 *   - Produces hls_output_bf16.bin for compare_tensor.py or manual inspection.
 */
static bool write_binary(const std::string &path, const bf16_t *data, std::size_t count) {
    std::ofstream file(path.c_str(), std::ios::binary);
    if (!file) {
        return false;
    }

    std::vector<std::uint16_t> temp(count);
    for (std::size_t index = 0; index < count; ++index) {
        temp[index] = static_cast<std::uint16_t>(data[index]);
    }

    file.write(reinterpret_cast<const char *>(&temp[0]), static_cast<std::streamsize>(count * sizeof(std::uint16_t)));
    return static_cast<bool>(file);
}

/*
 * Function: read_from_candidates
 * Input:
 *   - paths: possible locations of one BF16 tensor file.
 *   - count: expected element count.
 * Output:
 *   - data: loaded tensor buffer.
 *   - Returns true after the first successful load.
 * Operation:
 *   - Tries several relative paths because Vitis runs CSim from generated build directories.
 * LLM inference role:
 *   - Makes the simulation robust to GUI/command-line working directory differences.
 * Previous connection:
 *   - Receives candidate paths for input, weight, or golden data.
 * Next connection:
 *   - Supplies initialized buffers to the testbench main().
 */
static bool read_from_candidates(const std::vector<std::string> &paths, bf16_t *data, std::size_t count) {
    for (std::vector<std::string>::const_iterator it = paths.begin(); it != paths.end(); ++it) {
        if (read_binary(*it, data, count)) {
            std::cout << "loaded: " << *it << std::endl;
            return true;
        }
    }
    return false;
}

/*
 * Function: main
 * Input:
 *   - Reads input_bf16.bin, weight_bf16.bin, and golden_bf16.bin from disk.
 * Output:
 *   - Writes hls_output_bf16.bin and returns 0 on pass, 1 on mismatch/load failure.
 * Operation:
 *   - Calls rmsnorm_layer0_prefill(), compares output against golden, and prints error metrics.
 * LLM inference role:
 *   - Verifies the RMSNorm hardware module against the PyTorch/Python golden trace.
 * Previous connection:
 *   - Uses data converted from layer 0 prefill golden trace.
 * Next connection:
 *   - Confirms the RMSNorm block is ready to be connected before Q/K/V projection.
 */
int main() {
    static bf16_t input[RMSNORM_ELEMENTS];
    static bf16_t weight[RMSNORM_HIDDEN_SIZE];
    static bf16_t output[RMSNORM_ELEMENTS];
    static bf16_t golden[RMSNORM_ELEMENTS];

    const std::vector<std::string> input_paths = {
        "data/input_bf16.bin",
        "../data/input_bf16.bin",
        "../../data/input_bf16.bin",
        "../../../data/input_bf16.bin",
        "../../../../data/input_bf16.bin"
    };
    const std::vector<std::string> weight_paths = {
        "data/weight_bf16.bin",
        "../data/weight_bf16.bin",
        "../../data/weight_bf16.bin",
        "../../../data/weight_bf16.bin",
        "../../../../data/weight_bf16.bin"
    };
    const std::vector<std::string> golden_paths = {
        "data/golden_bf16.bin",
        "../data/golden_bf16.bin",
        "../../data/golden_bf16.bin",
        "../../../data/golden_bf16.bin",
        "../../../../data/golden_bf16.bin"
    };

    if (!read_from_candidates(input_paths, input, RMSNORM_ELEMENTS)) {
        std::cerr << "failed to load input_bf16.bin" << std::endl;
        return 1;
    }
    if (!read_from_candidates(weight_paths, weight, RMSNORM_HIDDEN_SIZE)) {
        std::cerr << "failed to load weight_bf16.bin" << std::endl;
        return 1;
    }
    if (!read_from_candidates(golden_paths, golden, RMSNORM_ELEMENTS)) {
        std::cerr << "failed to load golden_bf16.bin" << std::endl;
        return 1;
    }

    rmsnorm_layer0_prefill(input, weight, output, 1.0e-6f);

    const float abs_tol = 1.0e-2f;
    const float rel_tol = 1.0e-2f;
    float max_abs_err = 0.0f;
    float max_rel_err = 0.0f;
    double mean_abs_err = 0.0;
    int fail_count = 0;

    for (int index = 0; index < RMSNORM_ELEMENTS; ++index) {
        const float output_value = bf16_to_float(output[index]);
        const float golden_value = bf16_to_float(golden[index]);
        const float abs_err = std::fabs(output_value - golden_value);
        const float denom = std::max(std::fabs(golden_value), 1.0e-6f);
        const float rel_err = abs_err / denom;
        max_abs_err = std::max(max_abs_err, abs_err);
        max_rel_err = std::max(max_rel_err, rel_err);
        mean_abs_err += static_cast<double>(abs_err);
        if (abs_err > abs_tol && rel_err > rel_tol) {
            ++fail_count;
            if (fail_count <= 10) {
                std::cerr << "mismatch[" << index << "] output=" << output_value
                          << " golden=" << golden_value
                          << " abs=" << abs_err
                          << " rel=" << rel_err << std::endl;
            }
        }
    }

    mean_abs_err /= static_cast<double>(RMSNORM_ELEMENTS);
    write_binary("hls_output_bf16.bin", output, RMSNORM_ELEMENTS);

    std::cout << "max_abs_err  = " << max_abs_err << std::endl;
    std::cout << "mean_abs_err = " << mean_abs_err << std::endl;
    std::cout << "max_rel_err  = " << max_rel_err << std::endl;
    std::cout << "fail_count   = " << fail_count << std::endl;

    return fail_count == 0 ? 0 : 1;
}
