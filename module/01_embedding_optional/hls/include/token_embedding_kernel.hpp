#ifndef MODULE01_TOKEN_EMBEDDING_KERNEL_HPP
#define MODULE01_TOKEN_EMBEDDING_KERNEL_HPP

#include "ap_int.h"
#include "hls_half.h"

#ifdef TOKEN_EMBEDDING_COSIM_SMALL
static const int TOKEN_EMBEDDING_MAX_TOKENS = 4;
static const int TOKEN_EMBEDDING_HIDDEN_SIZE = 8;
static const int TOKEN_EMBEDDING_VOCAB_SIZE = 16;
#else
static const int TOKEN_EMBEDDING_MAX_TOKENS = 36;
static const int TOKEN_EMBEDDING_HIDDEN_SIZE = 896;
static const int TOKEN_EMBEDDING_VOCAB_SIZE = 151936;
#endif

extern "C" void token_embedding(
    const ap_int<32> *input_ids,
    const half *embedding_table,
    half *output,
    int token_count,
    int hidden_size,
    int vocab_size,
    ap_int<32> *status);

#endif
