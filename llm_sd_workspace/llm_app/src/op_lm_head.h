#ifndef OP_LM_HEAD_H_
#define OP_LM_HEAD_H_

#include <stdint.h>

#include "fpga_buffers.h"
#include "fpga_status.h"

#define LM_HEAD_HIDDEN_SIZE 896U
#define LM_HEAD_VOCAB_SIZE 151936U
#define LM_HEAD_HISTORY_WORDS 4748U
#define LM_HEAD_WEIGHT_BYTES 272269312U
#define LM_HEAD_HIDDEN_BYTES 1792U
#define LM_HEAD_HISTORY_BYTES 18992U
#define LM_HEAD_LOGITS_BYTES 303872U

#define LM_HEAD_FLAG_ENABLE_REPETITION_PENALTY 1U
#define LM_HEAD_FLAG_WANT_LOGITS 2U
#define LM_HEAD_FLAG_FIRST_CHUNK 4U
#define LM_HEAD_FLAG_LAST_CHUNK 8U

#define LM_HEAD_STATUS_OK 0U
#define LM_HEAD_STATUS_NOT_READY 1U
#define LM_HEAD_STATUS_ERROR 2U

typedef struct {
    uint32_t flags;
    uint32_t hidden_size;
    uint32_t vocab_size;
    uint32_t repetition_penalty_bits;
    uint32_t history_words;
    uint32_t selected_token;
    uint32_t selected_score_bits;
    uint32_t logits_bytes;
    uint32_t status;
} lm_head_params_t;

typedef struct {
    uint32_t flags;
    uint32_t hidden_size;
    uint32_t vocab_size;
    uint64_t total_bytes;
    uint64_t offset;
} lm_head_weight_params_t;

typedef struct {
    uint32_t ready;
    uint32_t upload_active;
    uint32_t hidden_size;
    uint32_t vocab_size;
    uint64_t total_bytes;
    uint64_t next_offset;
} lm_head_state_t;

fpga_status_t op_lm_head_load_weight(
    const fpga_buffer_t *chunk,
    lm_head_weight_params_t *params);
fpga_status_t op_lm_head_run(
    const fpga_buffer_t *hidden,
    const fpga_buffer_t *history,
    fpga_buffer_t *logits,
    lm_head_params_t *params);
void op_lm_head_get_state(lm_head_state_t *state);
void *op_lm_head_weight_storage_addr(void);
uint64_t op_lm_head_weight_storage_bytes(void);

#endif
