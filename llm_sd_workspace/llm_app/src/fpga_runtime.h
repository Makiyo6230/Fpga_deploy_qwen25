#ifndef FPGA_RUNTIME_H_
#define FPGA_RUNTIME_H_

#include <stdint.h>

#include "fpga_buffers.h"
#include "fpga_inference_scheduler.h"
#include "fpga_protocol.h"
#include "fpga_status.h"

typedef struct fpga_runtime {
    fpga_buffer_pool_t buffers;
    fpga_scheduler_t scheduler;
} fpga_runtime_t;

fpga_status_t fpga_runtime_init(fpga_runtime_t *runtime);
fpga_status_t fpga_runtime_dispatch(
    fpga_runtime_t *runtime,
    const fpga_request_header_t *request,
    const uint8_t *payload,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes,
    uint32_t *hw_time_us);
fpga_status_t fpga_runtime_run_embedding_local(
    fpga_runtime_t *runtime,
    uint32_t token_id,
    uint32_t *hw_time_us);
fpga_status_t fpga_runtime_run_embedding_block_local(
    fpga_runtime_t *runtime,
    const uint32_t *token_ids,
    uint32_t token_count,
    uint32_t *hw_time_us);
fpga_status_t fpga_runtime_run_qwen_layer_local(
    fpga_runtime_t *runtime,
    uint32_t layer_id,
    uint32_t cache_start,
    uint32_t cache_len,
    uint32_t reset_kv,
    uint32_t *hw_time_us);
fpga_status_t fpga_runtime_run_qwen_layer_block_local(
    fpga_runtime_t *runtime,
    uint32_t layer_id,
    uint32_t row_count,
    uint32_t cache_start,
    uint32_t cache_len,
    uint32_t reset_kv,
    uint32_t causal,
    uint32_t *hw_time_us);
fpga_status_t fpga_runtime_run_final_head_local(
    fpga_runtime_t *runtime,
    uint32_t *selected_token,
    uint32_t *hw_time_us);
void fpga_runtime_reset_qwen_layer_state(fpga_runtime_t *runtime);
void fpga_runtime_set_qwen_layer_pl_kv_direct(fpga_runtime_t *runtime, uint32_t enable);
void fpga_runtime_record_module_time(fpga_runtime_t *runtime, uint32_t module_id, uint32_t time_us);
fpga_status_t fpga_tcp_server_start(fpga_runtime_t *runtime);

#endif
