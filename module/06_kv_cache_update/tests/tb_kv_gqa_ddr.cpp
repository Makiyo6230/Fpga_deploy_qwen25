#include "../src/kv_gqa_ddr.h"
#include <iostream>

static int in_idx(int h, int t, int d) { return (h * KV_DDR_MAX_UPDATE_TOKENS + t) * KV_DDR_HEAD_DIM + d; }
static int repeat_idx(int q, int p, int len, int d) { return (q * len + p) * KV_DDR_HEAD_DIM + d; }
static kv_ddr_word_t value(int kind, int h, int p, int d) { return (unsigned short)(kind * 0x4000 + h * 0x1000 + p * 64 + d); }
static void fill(kv_ddr_word_t *k, kv_ddr_word_t *v, int count, int pos) {
    for (int h=0; h<2; ++h) for (int t=0; t<count; ++t) for (int d=0; d<64; ++d) {
        k[in_idx(h,t,d)] = value(1,h,pos+t,d); v[in_idx(h,t,d)] = value(2,h,pos+t,d);
    }
}
int main() {
    static kv_ddr_word_t k_cache[KV_DDR_TOTAL_ELEMENTS] = {};
    static kv_ddr_word_t v_cache[KV_DDR_TOTAL_ELEMENTS] = {};
    static kv_ddr_word_t k_in[KV_DDR_INPUT_ELEMENTS] = {}, v_in[KV_DDR_INPUT_ELEMENTS] = {};
    static kv_ddr_word_t k_rep[KV_DDR_DEBUG_REPEAT_ELEMENTS] = {}, v_rep[KV_DDR_DEBUG_REPEAT_ELEMENTS] = {};
    int len=0, status=0;
    fill(k_in,v_in,36,0);
    qwen_kv_gqa_ddr(k_in,v_in,k_cache,v_cache,k_rep,v_rep,0,0,36,0,&len,&status);
    if (status || len != 36) return 1;
    fill(k_in,v_in,1,36);
    qwen_kv_gqa_ddr(k_in,v_in,k_cache,v_cache,k_rep,v_rep,0,36,1,1,&len,&status);
    if (status || len != 37) return 2;
    for (int q=0;q<14;++q) for(int p=0;p<len;++p) for(int d=0;d<64;++d) {
        int h=q/7, i=repeat_idx(q,p,len,d);
        if(k_rep[i]!=value(1,h,p,d) || v_rep[i]!=value(2,h,p,d)) return 3;
    }
    fill(k_in,v_in,1,0);
    qwen_kv_gqa_ddr(k_in,v_in,k_cache,v_cache,k_rep,v_rep,1,0,1,0,&len,&status);
    if(status || k_cache[((1*2)*KV_DDR_MAX_SEQ)*64] != value(1,0,0,0)) return 4;
    qwen_kv_gqa_ddr(k_in,v_in,k_cache,v_cache,k_rep,v_rep,24,0,1,0,&len,&status);
    if(status != KV_DDR_BAD_LAYER) return 5;
    std::cout << "PASS: DDR cache update, layer isolation, decode append, and GQA repeat" << std::endl;
    return 0;
}
