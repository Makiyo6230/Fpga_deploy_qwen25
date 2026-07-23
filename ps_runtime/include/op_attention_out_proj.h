#ifndef OP_ATTENTION_OUT_PROJ_H_
#define OP_ATTENTION_OUT_PROJ_H_

#include <stdint.h>

#include "fpga_buffers.h"
#include "fpga_status.h"

typedef struct {
    uint32_t row_count;
    uint32_t hidden_size;
} attention_out_proj_params_t;

fpga_status_t op_attention_out_proj_run(
    const fpga_buffer_t *input,
    const fpga_buffer_t *weight,
    const fpga_buffer_t *output,
    const attention_out_proj_params_t *params);

#endif

