#ifndef FPGA_INFERENCE_SCHEDULER_H_
#define FPGA_INFERENCE_SCHEDULER_H_

#include <stdint.h>

#include "fpga_status.h"

struct fpga_runtime;

#define FPGA_RUN_GENERATE_MAGIC 0x314E4547U
#define FPGA_RUN_GENERATE_FLAG_RESET_SESSION 0x00000001U
#define FPGA_RUN_GENERATE_FLAG_DEBUG_TRACE 0x00000002U
#define FPGA_RUN_GENERATE_FLAG_DISABLE_PL_KV_DIRECT 0x00000004U
#define FPGA_RUN_GENERATE_ALLOWED_FLAGS \
    (FPGA_RUN_GENERATE_FLAG_RESET_SESSION | FPGA_RUN_GENERATE_FLAG_DEBUG_TRACE | \
     FPGA_RUN_GENERATE_FLAG_DISABLE_PL_KV_DIRECT)
#define FPGA_RUN_GENERATE_STOP_DISABLED 0xFFFFFFFFU
#define FPGA_SCHEDULER_MAX_PROMPT_TOKENS 36U
#define FPGA_SCHEDULER_MAX_TOTAL_TOKENS 64U
#define FPGA_SCHEDULER_VOCAB_SIZE 151936U
#define FPGA_SCHEDULER_STATE_COUNT 8U
#define FPGA_SCHEDULER_MODULE_COUNT 32U

typedef enum {
    FPGA_SCHED_IDLE = 0,
    FPGA_SCHED_PREFILL_EMBED = 1,
    FPGA_SCHED_PREFILL_LAYER = 2,
    FPGA_SCHED_DECODE_EMBED = 3,
    FPGA_SCHED_DECODE_LAYER = 4,
    FPGA_SCHED_FINAL_HEAD = 5,
    FPGA_SCHED_COMPLETE = 6,
    FPGA_SCHED_ERROR = 7
} fpga_scheduler_state_t;

typedef enum {
    FPGA_SCHED_PERF_EMBEDDING = 0,
    FPGA_SCHED_PERF_INPUT_RMS_WEIGHT_LOAD = 1,
    FPGA_SCHED_PERF_INPUT_RMS = 2,
    FPGA_SCHED_PERF_QKV_WEIGHT_LOAD = 3,
    FPGA_SCHED_PERF_QKV_PROJECTION = 4,
    FPGA_SCHED_PERF_ROPE_TABLE_LOAD = 5,
    FPGA_SCHED_PERF_ROPE = 6,
    FPGA_SCHED_PERF_KV_SHADOW_STORE = 7,
    FPGA_SCHED_PERF_KV_TRANSPOSE_UPDATE = 8,
    FPGA_SCHED_PERF_KV_CACHE_UPDATE = 9,
    FPGA_SCHED_PERF_Q_TRANSPOSE = 10,
    FPGA_SCHED_PERF_KV_SHADOW_COMPACT_LOAD = 11,
    FPGA_SCHED_PERF_QK_SOFTMAX_ATTENTION = 12,
    FPGA_SCHED_PERF_ATTN_OUT_WEIGHT_LOAD = 13,
    FPGA_SCHED_PERF_ATTN_OUT_PROJ = 14,
    FPGA_SCHED_PERF_ATTN_RESIDUAL_ADD = 15,
    FPGA_SCHED_PERF_POST_RMS_WEIGHT_LOAD = 16,
    FPGA_SCHED_PERF_POST_RMS = 17,
    FPGA_SCHED_PERF_SWIGLU_BF16_TO_FP16 = 18,
    FPGA_SCHED_PERF_SWIGLU_WEIGHT_LOAD = 19,
    FPGA_SCHED_PERF_SWIGLU_MLP = 20,
    FPGA_SCHED_PERF_SWIGLU_FP32_TO_BF16 = 21,
    FPGA_SCHED_PERF_MLP_RESIDUAL_ADD = 22,
    FPGA_SCHED_PERF_FINAL_RMS_WEIGHT_LOAD = 23,
    FPGA_SCHED_PERF_FINAL_RMS = 24,
    FPGA_SCHED_PERF_FINAL_BF16_TO_FP16 = 25,
    FPGA_SCHED_PERF_LM_HEAD = 26
} fpga_scheduler_perf_module_t;

typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint32_t prompt_len;
    uint32_t max_new_tokens;
    uint32_t stop_token_id;
    uint32_t flags;
} fpga_generate_request_payload_t;

typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint32_t state;
    uint32_t prompt_len;
    uint32_t generated_len;
    uint32_t cache_len;
    uint32_t error_layer;
    uint32_t error_state;
    uint32_t output_bytes;
} fpga_generate_response_payload_t;

/* Optional trailer appended only when DEBUG_TRACE is requested. */
typedef struct __attribute__((packed)) {
    uint32_t magic;
    uint32_t version;
    uint32_t bytes;
    uint32_t step_count;
    uint32_t last_state;
    uint32_t last_layer;
    uint32_t last_token;
    uint32_t last_selected_token;
    uint32_t state_count[FPGA_SCHEDULER_STATE_COUNT];
    uint32_t state_time_us[FPGA_SCHEDULER_STATE_COUNT];
    uint32_t module_count[FPGA_SCHEDULER_MODULE_COUNT];
    uint32_t module_time_us[FPGA_SCHEDULER_MODULE_COUNT];
} fpga_generate_debug_trace_t;

#define FPGA_RUN_GENERATE_TRACE_MAGIC 0x31435254U
#define FPGA_RUN_GENERATE_TRACE_VERSION 2U

typedef struct {
    uint32_t busy;
    uint32_t response_ready;
    uint32_t request_id_low;
    uint32_t request_id_high;
    fpga_scheduler_state_t state;
    fpga_status_t result_status;
    uint32_t prompt_len;
    uint32_t max_new_tokens;
    uint32_t stop_token_id;
    uint32_t prompt_index;
    uint32_t generated_len;
    uint32_t current_token;
    uint32_t cache_len;
    uint32_t layer_id;
    uint32_t error_layer;
    uint32_t error_state;
    uint32_t last_hw_time_us;
    uint32_t last_total_time_us;
    uint32_t job_total_time_us;
    uint32_t debug_trace_enabled;
    uint32_t step_count;
    uint32_t last_state;
    uint32_t last_token;
    uint32_t last_selected_token;
    uint32_t state_count[FPGA_SCHEDULER_STATE_COUNT];
    uint32_t state_time_us[FPGA_SCHEDULER_STATE_COUNT];
    uint32_t module_count[FPGA_SCHEDULER_MODULE_COUNT];
    uint32_t module_time_us[FPGA_SCHEDULER_MODULE_COUNT];
    uint32_t prompt_tokens[FPGA_SCHEDULER_MAX_PROMPT_TOKENS];
    uint32_t generated_tokens[FPGA_SCHEDULER_MAX_TOTAL_TOKENS];
} fpga_scheduler_t;

void fpga_scheduler_init(fpga_scheduler_t *scheduler);
fpga_status_t fpga_scheduler_submit_generate(
    struct fpga_runtime *runtime,
    uint64_t request_id,
    const uint8_t *payload,
    uint32_t payload_bytes);
fpga_status_t fpga_scheduler_step(struct fpga_runtime *runtime);
uint32_t fpga_scheduler_is_busy(const fpga_scheduler_t *scheduler);
uint32_t fpga_scheduler_response_ready(const fpga_scheduler_t *scheduler);
fpga_status_t fpga_scheduler_build_response(
    const fpga_scheduler_t *scheduler,
    uint8_t *response_payload,
    uint32_t response_capacity,
    uint32_t *response_bytes);
void fpga_scheduler_release(fpga_scheduler_t *scheduler);
void fpga_scheduler_abort(fpga_scheduler_t *scheduler);

#endif
