#ifndef OP_QK_SOFTMAX_H_
#define OP_QK_SOFTMAX_H_

#include <stdint.h>

#include "fpga_buffers.h"
#include "fpga_status.h"

typedef struct {
    uint32_t query_len;
    uint32_t key_len;
    uint32_t num_heads;
    uint32_t num_kv_heads;
    uint32_t head_dim;
    uint32_t scale_bits;
    uint32_t causal;
} qk_softmax_params_t;

fpga_status_t op_qk_softmax_run(
    const fpga_buffer_t *q_input,
    const fpga_buffer_t *k_input,
    const fpga_buffer_t *mask,
    const fpga_buffer_t *prob_output,
    const qk_softmax_params_t *params);

fpga_status_t op_qk_softmax_attention_run(
    const fpga_buffer_t *q_input,
    const fpga_buffer_t *k_input,
    const fpga_buffer_t *v_input,
    const fpga_buffer_t *context_output,
    const fpga_buffer_t *prob_output,
    const qk_softmax_params_t *params);

#endif
