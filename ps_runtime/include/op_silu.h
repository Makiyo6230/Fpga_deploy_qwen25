#ifndef OP_SILU_H_
#define OP_SILU_H_

#include <stdint.h>

#include "fpga_buffers.h"
#include "fpga_status.h"

typedef struct {
    uint32_t element_count;
} silu_params_t;

fpga_status_t op_silu_run(
    const fpga_buffer_t *input,
    const fpga_buffer_t *output,
    const silu_params_t *params);

#endif

