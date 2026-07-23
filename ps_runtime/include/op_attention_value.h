#ifndef OP_ATTENTION_VALUE_H_
#define OP_ATTENTION_VALUE_H_

#include <stdint.h>

#include "fpga_buffers.h"
#include "fpga_status.h"

typedef struct {
    uint32_t query_len;
    uint32_t key_len;
    uint32_t num_heads;
    uint32_t head_dim;
} attention_value_params_t;

fpga_status_t op_attention_value_run(
    const fpga_buffer_t *prob_input,
    const fpga_buffer_t *v_input,
    const fpga_buffer_t *output,
    const attention_value_params_t *params);

#endif

