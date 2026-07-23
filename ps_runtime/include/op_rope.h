#ifndef OP_ROPE_H_
#define OP_ROPE_H_

#include <stdint.h>

#include "fpga_buffers.h"
#include "fpga_status.h"

typedef struct {
    uint32_t token_count;
    uint32_t num_heads;
    uint32_t num_kv_heads;
    uint32_t head_dim;
    uint32_t position_offset;
} rope_params_t;

fpga_status_t op_rope_run(
    const fpga_buffer_t *q_input,
    const fpga_buffer_t *k_input,
    const fpga_buffer_t *rope_table,
    const fpga_buffer_t *q_output,
    const fpga_buffer_t *k_output,
    const rope_params_t *params);

#endif

