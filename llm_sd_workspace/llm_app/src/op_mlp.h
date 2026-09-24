#ifndef OP_MLP_H_
#define OP_MLP_H_

#include <stdint.h>

#include "fpga_buffers.h"
#include "fpga_status.h"

typedef struct {
    uint32_t row_count;
    uint32_t hidden_size;
    uint32_t intermediate_size;
} mlp_params_t;

fpga_status_t op_mlp_run(
    const fpga_buffer_t *input,
    const fpga_buffer_t *w1,
    const fpga_buffer_t *w2,
    const fpga_buffer_t *output,
    const mlp_params_t *params);

#endif

