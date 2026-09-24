#ifndef OP_EMBEDDING_H_
#define OP_EMBEDDING_H_

#include <stdint.h>

#include "fpga_buffers.h"
#include "fpga_status.h"

#define EMBEDDING_HIDDEN_SIZE 896U
#define EMBEDDING_VOCAB_SIZE 151936U
#define EMBEDDING_WEIGHT_BYTES 272269312U
#define EMBEDDING_TOKEN_ID_BYTES 4U
#define EMBEDDING_ELEMENT_BYTES 2U
#define EMBEDDING_MAX_TOKENS 36U

#define EMBEDDING_FLAG_FIRST_CHUNK 4U
#define EMBEDDING_FLAG_LAST_CHUNK 8U

#define EMBEDDING_STATUS_OK 0U
#define EMBEDDING_STATUS_NOT_READY 1U
#define EMBEDDING_STATUS_ERROR 2U

typedef struct {
    uint32_t token_count;
    uint32_t hidden_size;
    uint32_t vocab_size;
    uint32_t output_bytes;
    uint32_t status;
} embedding_params_t;

typedef struct {
    uint32_t flags;
    uint32_t hidden_size;
    uint32_t vocab_size;
    uint64_t total_bytes;
    uint64_t offset;
} embedding_weight_params_t;

typedef struct {
    uint32_t ready;
    uint32_t upload_active;
    uint32_t hidden_size;
    uint32_t vocab_size;
    uint64_t total_bytes;
    uint64_t next_offset;
} embedding_state_t;

fpga_status_t op_embedding_load_weight(
    const fpga_buffer_t *chunk,
    embedding_weight_params_t *params);
fpga_status_t op_embedding_run(
    const fpga_buffer_t *token_ids,
    fpga_buffer_t *output,
    embedding_params_t *params);
void op_embedding_get_state(embedding_state_t *state);

#endif
