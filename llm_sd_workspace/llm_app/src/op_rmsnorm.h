#ifndef OP_RMSNORM_H_
#define OP_RMSNORM_H_

#include <stdint.h>

#include "fpga_buffers.h"
#include "fpga_status.h"

typedef struct {
    uint32_t row_count;
    uint32_t hidden_size;
    uint32_t eps_bits;
} rmsnorm_params_t;

fpga_status_t op_rmsnorm_run(
    const fpga_buffer_t *input,
    const fpga_buffer_t *weight,
    const fpga_buffer_t *output,
    const rmsnorm_params_t *params);

#endif

