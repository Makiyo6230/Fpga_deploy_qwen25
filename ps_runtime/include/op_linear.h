#ifndef OP_LINEAR_H_
#define OP_LINEAR_H_

#include <stdint.h>

#include "fpga_buffers.h"
#include "fpga_status.h"

typedef struct {
    uint32_t m;
    uint32_t n;
    uint32_t k;
} linear_params_t;

fpga_status_t op_linear_run(
    const fpga_buffer_t *input,
    const fpga_buffer_t *weight,
    const fpga_buffer_t *output,
    const linear_params_t *params);

#endif

