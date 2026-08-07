#include "token_embedding_kernel.hpp"

extern "C" void token_embedding(
    const ap_int<32> *input_ids,
    const half *embedding_table,
    half *output,
    int token_count,
    int hidden_size,
    int vocab_size,
    ap_int<32> *status) {
#ifdef TOKEN_EMBEDDING_COSIM_SMALL
#pragma HLS INTERFACE m_axi port=input_ids offset=slave bundle=gmem_io depth=4
#pragma HLS INTERFACE m_axi port=embedding_table offset=slave bundle=gmem_weight depth=128
#pragma HLS INTERFACE m_axi port=output offset=slave bundle=gmem_io depth=32
#else
#pragma HLS INTERFACE m_axi port=input_ids offset=slave bundle=gmem_io depth=36
#pragma HLS INTERFACE m_axi port=embedding_table offset=slave bundle=gmem_weight depth=136134656 max_read_burst_length=256 num_read_outstanding=16
#pragma HLS INTERFACE m_axi port=output offset=slave bundle=gmem_io depth=32256 max_write_burst_length=256 num_write_outstanding=16
#endif
#pragma HLS INTERFACE s_axilite port=input_ids bundle=control
#pragma HLS INTERFACE s_axilite port=embedding_table bundle=control
#pragma HLS INTERFACE s_axilite port=output bundle=control
#pragma HLS INTERFACE s_axilite port=token_count bundle=control
#pragma HLS INTERFACE s_axilite port=hidden_size bundle=control
#pragma HLS INTERFACE s_axilite port=vocab_size bundle=control
#pragma HLS INTERFACE s_axilite port=status bundle=control
#pragma HLS INTERFACE s_axilite port=return bundle=control

    ap_int<32> local_status = 0;
    const int rows = token_count > TOKEN_EMBEDDING_MAX_TOKENS
                         ? TOKEN_EMBEDDING_MAX_TOKENS
                         : token_count;
    const int cols = hidden_size > TOKEN_EMBEDDING_HIDDEN_SIZE
                         ? TOKEN_EMBEDDING_HIDDEN_SIZE
                         : hidden_size;
    const int vocab = vocab_size > TOKEN_EMBEDDING_VOCAB_SIZE
                          ? TOKEN_EMBEDDING_VOCAB_SIZE
                          : vocab_size;

token_loop:
    for (int row = 0; row < rows; ++row) {
#pragma HLS LOOP_TRIPCOUNT min=1 max=36
        const int token_id = static_cast<int>(input_ids[row]);
        const bool valid_token = token_id >= 0 && token_id < vocab;
        if (!valid_token) {
            local_status = -1;
        }

hidden_loop:
        for (int hidden = 0; hidden < cols; ++hidden) {
#pragma HLS LOOP_TRIPCOUNT min=1 max=896
#pragma HLS PIPELINE II=1
            const int out_index = row * hidden_size + hidden;
            if (valid_token) {
                const int weight_index = token_id * hidden_size + hidden;
                output[out_index] = embedding_table[weight_index];
            } else {
                output[out_index] = half(0.0f);
            }
        }
    }

    *status = local_status;
}
