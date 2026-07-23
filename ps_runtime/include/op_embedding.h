#ifndef OP_EMBEDDING_H_
#define OP_EMBEDDING_H_

#include <stdint.h>

#include "fpga_buffers.h"
#include "fpga_status.h"

typedef struct {
    uint32_t token_count;
    uint32_t hidden_size;
    uint32_t vocab_size;
} embedding_params_t;

fpga_status_t op_embedding_run(
    const fpga_buffer_t *token_ids,
    const fpga_buffer_t *embedding_weight,
    const fpga_buffer_t *output,
    const embedding_params_t *params);

#endif

