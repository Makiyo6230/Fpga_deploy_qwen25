#ifndef OP_ADD_H_
#define OP_ADD_H_

#include <stdint.h>

#include "fpga_buffers.h"
#include "fpga_status.h"

typedef struct {
    uint32_t element_count;
} add_params_t;

fpga_status_t op_add_run(
    const fpga_buffer_t *input0,
    const fpga_buffer_t *input1,
    const fpga_buffer_t *output,
    const add_params_t *params);

#endif

