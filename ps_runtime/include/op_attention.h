#ifndef OP_ATTENTION_H_
#define OP_ATTENTION_H_

#include <stdint.h>

#include "fpga_buffers.h"
#include "fpga_status.h"

typedef struct {
    uint32_t seq_len;
    uint32_t hidden_size;
    uint32_t num_heads;
    uint32_t scale_bits;
} attention_params_t;

fpga_status_t op_attention_run(
    const fpga_buffer_t *q,
    const fpga_buffer_t *k,
    const fpga_buffer_t *v,
    const fpga_buffer_t *output,
    const attention_params_t *params);

#endif

