#ifndef OP_GQA_REPEAT_H_
#define OP_GQA_REPEAT_H_

#include <stdint.h>

#include "fpga_buffers.h"
#include "fpga_status.h"

typedef struct {
    uint32_t token_count;
    uint32_t num_heads;
    uint32_t num_kv_heads;
    uint32_t head_dim;
} gqa_repeat_params_t;

fpga_status_t op_gqa_repeat_run(
    const fpga_buffer_t *kv_input,
    const fpga_buffer_t *kv_output,
    const gqa_repeat_params_t *params);

#endif

