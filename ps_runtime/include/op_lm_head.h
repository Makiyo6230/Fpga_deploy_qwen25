#ifndef OP_LM_HEAD_H_
#define OP_LM_HEAD_H_

#include <stdint.h>

#include "fpga_buffers.h"
#include "fpga_status.h"

typedef struct {
    uint32_t row_count;
    uint32_t hidden_size;
    uint32_t vocab_size;
    uint32_t return_top_k;
} lm_head_params_t;

fpga_status_t op_lm_head_run(
    const fpga_buffer_t *hidden,
    const fpga_buffer_t *weight,
    const fpga_buffer_t *output,
    const lm_head_params_t *params);

#endif

