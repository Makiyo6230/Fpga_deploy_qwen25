#ifndef OP_QKV_PROJECTION_H_
#define OP_QKV_PROJECTION_H_

#include <stdint.h>

#include "fpga_buffers.h"
#include "fpga_status.h"

typedef struct {
    uint32_t row_count;
    uint32_t hidden_size;
    uint32_t num_heads;
    uint32_t num_kv_heads;
    uint32_t head_dim;
} qkv_projection_params_t;

fpga_status_t op_qkv_projection_run(
    const fpga_buffer_t *input,
    const fpga_buffer_t *q_weight,
    const fpga_buffer_t *k_weight,
    const fpga_buffer_t *v_weight,
    const fpga_buffer_t *q_bias,
    const fpga_buffer_t *k_bias,
    const fpga_buffer_t *v_bias,
    const fpga_buffer_t *q_output,
    const fpga_buffer_t *k_output,
    const fpga_buffer_t *v_output,
    const qkv_projection_params_t *params);

#endif
