#include "token_embedding_kernel.hpp"

#include <cmath>
#include <iostream>
#include <vector>

int main() {
    const int tokens = TOKEN_EMBEDDING_MAX_TOKENS;
    const int hidden = TOKEN_EMBEDDING_HIDDEN_SIZE;
    const int vocab = TOKEN_EMBEDDING_VOCAB_SIZE;

    std::vector<ap_int<32> > ids(tokens);
    std::vector<half> table(vocab * hidden);
    std::vector<half> output(tokens * hidden);
    ap_int<32> status = 123;

    for (int i = 0; i < tokens; ++i) {
        ids[i] = i % vocab;
    }
    ids[tokens - 1] = vocab + 1;

    for (int token = 0; token < vocab; ++token) {
        for (int h = 0; h < hidden; ++h) {
            table[token * hidden + h] = half(static_cast<float>(token * 0.25f + h * 0.01f));
        }
    }

    token_embedding(
        ids.data(),
        table.data(),
        output.data(),
        tokens,
        hidden,
        vocab,
        &status);

    int mismatches = 0;
    for (int row = 0; row < tokens; ++row) {
        for (int h = 0; h < hidden; ++h) {
            const float got = static_cast<float>(output[row * hidden + h]);
            const bool valid = row != tokens - 1;
            const float expected = valid
                                       ? static_cast<float>(table[static_cast<int>(ids[row]) * hidden + h])
                                       : 0.0f;
            if (std::fabs(got - expected) > 0.001f) {
                ++mismatches;
            }
        }
    }

    if (status != -1) {
        std::cerr << "Expected status -1, got " << status << "\n";
        return 1;
    }
    if (mismatches != 0) {
        std::cerr << "Mismatches: " << mismatches << "\n";
        return 1;
    }

    std::cout << "token_embedding_tb PASS\n";
    return 0;
}
