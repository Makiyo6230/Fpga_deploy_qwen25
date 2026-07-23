#ifndef OP_SWIGLU_MLP_H_
#define OP_SWIGLU_MLP_H_

#include <stdint.h>

#include "fpga_buffers.h"
#include "fpga_status.h"

typedef struct {
    uint32_t row_count;
    uint32_t hidden_size;
    uint32_t intermediate_size;
} swiglu_mlp_params_t;

fpga_status_t op_swiglu_mlp_run(
    const fpga_buffer_t *input,
    const fpga_buffer_t *gate_weight,
    const fpga_buffer_t *up_weight,
    const fpga_buffer_t *down_weight,
    const fpga_buffer_t *output,
    const swiglu_mlp_params_t *params);

#endif

