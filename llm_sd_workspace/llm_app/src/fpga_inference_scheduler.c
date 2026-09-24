#include "fpga_inference_scheduler.h"

#include <string.h>

#include "fpga_runtime.h"
#include "sd_weight_store.h"

#ifdef XILINX_STANDALONE
#include "xil_printf.h"
#endif

static uint32_t scheduler_sat_add_u32(uint32_t lhs, uint32_t rhs)
{
    return (0xFFFFFFFFU - lhs < rhs) ? 0xFFFFFFFFU : lhs + rhs;
}

static void scheduler_fail(fpga_scheduler_t *scheduler, fpga_status_t status)
{
    scheduler->result_status = status;
    scheduler->error_layer = scheduler->layer_id;
    scheduler->error_state = scheduler->state;
    scheduler->state = FPGA_SCHED_ERROR;
    scheduler->busy = 0U;
    scheduler->response_ready = 1U;
#ifdef XILINX_STANDALONE
    xil_printf(
        "[SCHED] error status=%lu layer=%lu state=%lu cache_len=%lu\r\n",
        (unsigned long)status,
        (unsigned long)scheduler->error_layer,
        (unsigned long)scheduler->error_state,
        (unsigned long)scheduler->cache_len);
#endif
}

static void scheduler_record_step(
    fpga_scheduler_t *scheduler,
    fpga_scheduler_state_t state,
    fpga_status_t status,
    uint32_t time_us)
{
    if (scheduler == 0) {
        return;
    }
    scheduler->step_count++;
    scheduler->last_state = (uint32_t)state;
    if ((uint32_t)state < FPGA_SCHEDULER_STATE_COUNT) {
        scheduler->state_count[(uint32_t)state]++;
        scheduler->state_time_us[(uint32_t)state] =
            scheduler_sat_add_u32(scheduler->state_time_us[(uint32_t)state], time_us);
    }
#ifdef XILINX_STANDALONE
    if (scheduler->debug_trace_enabled != 0U) {
        xil_printf(
            "[SCHED] done state=%lu status=%lu op_us=%lu layer=%lu cache=%lu next=%lu\r\n",
            (unsigned long)state,
            (unsigned long)status,
            (unsigned long)time_us,
            (unsigned long)scheduler->layer_id,
            (unsigned long)scheduler->cache_len,
            (unsigned long)scheduler->state);
    }
#endif
}

void fpga_scheduler_init(fpga_scheduler_t *scheduler)
{
    if (scheduler == 0) {
        return;
    }
    memset(scheduler, 0, sizeof(*scheduler));
    scheduler->state = FPGA_SCHED_IDLE;
    scheduler->result_status = FPGA_STATUS_OK;
    scheduler->stop_token_id = FPGA_RUN_GENERATE_STOP_DISABLED;
}

fpga_status_t fpga_scheduler_submit_generate(
    struct fpga_runtime *runtime,
    uint64_t request_id,
    const uint8_t *payload,
    uint32_t payload_bytes)
{
    fpga_scheduler_t *scheduler;
    fpga_generate_request_payload_t request;
    const uint8_t *token_bytes;
    uint32_t i;

    if (runtime == 0 || payload == 0 || payload_bytes < sizeof(request)) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    scheduler = &runtime->scheduler;
    if (scheduler->busy != 0U) {
        return FPGA_STATUS_BUSY;
    }
    if (sd_weight_store_model_ready() == 0U) {
        return FPGA_STATUS_MODEL_NOT_READY;
    }

    memcpy(&request, payload, sizeof(request));
    if (request.magic != FPGA_RUN_GENERATE_MAGIC ||
        request.prompt_len == 0U ||
        request.prompt_len > FPGA_SCHEDULER_MAX_PROMPT_TOKENS ||
        request.max_new_tokens == 0U ||
        request.max_new_tokens > FPGA_SCHEDULER_MAX_TOTAL_TOKENS ||
        request.prompt_len + request.max_new_tokens > FPGA_SCHEDULER_MAX_TOTAL_TOKENS ||
        (request.flags & ~FPGA_RUN_GENERATE_ALLOWED_FLAGS) != 0U ||
        payload_bytes != sizeof(request) + request.prompt_len * sizeof(uint32_t)) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    fpga_scheduler_init(scheduler);
    token_bytes = payload + sizeof(request);
    for (i = 0U; i < request.prompt_len; ++i) {
        uint32_t token_id;
        memcpy(&token_id, token_bytes + i * sizeof(token_id), sizeof(token_id));
        if (token_id >= FPGA_SCHEDULER_VOCAB_SIZE) {
            return FPGA_STATUS_BAD_REQUEST;
        }
        scheduler->prompt_tokens[i] = token_id;
    }

    scheduler->busy = 1U;
    scheduler->request_id_low = (uint32_t)request_id;
    scheduler->request_id_high = (uint32_t)(request_id >> 32U);
    scheduler->state = FPGA_SCHED_PREFILL_EMBED;
    scheduler->prompt_len = request.prompt_len;
    scheduler->max_new_tokens = request.max_new_tokens;
    scheduler->stop_token_id = request.stop_token_id;
    scheduler->prompt_index = 0U;
    scheduler->generated_len = 0U;
    scheduler->current_token = scheduler->prompt_tokens[0];
    scheduler->cache_len = 0U;
    scheduler->layer_id = 0U;
    scheduler->result_status = FPGA_STATUS_OK;
    scheduler->response_ready = 0U;
    scheduler->debug_trace_enabled =
        (request.flags & FPGA_RUN_GENERATE_FLAG_DEBUG_TRACE) != 0U ? 1U : 0U;
    fpga_runtime_reset_qwen_layer_state(runtime);
    fpga_runtime_set_qwen_layer_pl_kv_direct(
        runtime,
        (request.flags & FPGA_RUN_GENERATE_FLAG_DISABLE_PL_KV_DIRECT) == 0U ? 1U : 0U);
#ifdef XILINX_STANDALONE
    if (scheduler->debug_trace_enabled != 0U) {
        xil_printf(
            "[SCHED] accepted prompt=%lu max_new=%lu reset=%lu pl_kv_direct=%lu\r\n",
            (unsigned long)scheduler->prompt_len,
            (unsigned long)scheduler->max_new_tokens,
            (unsigned long)((request.flags & FPGA_RUN_GENERATE_FLAG_RESET_SESSION) != 0U),
            (unsigned long)((request.flags & FPGA_RUN_GENERATE_FLAG_DISABLE_PL_KV_DIRECT) == 0U));
    }
#endif
    return FPGA_STATUS_OK;
}

fpga_status_t fpga_scheduler_step(struct fpga_runtime *runtime)
{
    fpga_scheduler_t *scheduler;
    fpga_status_t status;
    uint32_t time_us = 0U;
    uint32_t selected_token = 0U;
    fpga_scheduler_state_t state_before;

    if (runtime == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    scheduler = &runtime->scheduler;
    if (scheduler->busy == 0U) {
        return scheduler->result_status;
    }

    state_before = scheduler->state;
    scheduler->last_state = (uint32_t)state_before;
    scheduler->last_token = scheduler->current_token;
#ifdef XILINX_STANDALONE
    if (scheduler->debug_trace_enabled != 0U) {
        xil_printf(
            "[SCHED] begin state=%lu layer=%lu prompt=%lu/%lu generated=%lu/%lu cache=%lu token=%lu\r\n",
            (unsigned long)state_before,
            (unsigned long)scheduler->layer_id,
            (unsigned long)scheduler->prompt_index,
            (unsigned long)scheduler->prompt_len,
            (unsigned long)scheduler->generated_len,
            (unsigned long)scheduler->max_new_tokens,
            (unsigned long)scheduler->cache_len,
            (unsigned long)scheduler->current_token);
    }
#endif

    switch (scheduler->state) {
    case FPGA_SCHED_PREFILL_EMBED:
        status = fpga_runtime_run_embedding_block_local(
            runtime,
            scheduler->prompt_tokens,
            scheduler->prompt_len,
            &time_us);
        scheduler->last_hw_time_us = time_us;
        scheduler->last_total_time_us = time_us;
        scheduler->job_total_time_us += time_us;
        scheduler_record_step(scheduler, state_before, status, time_us);
        if (status != FPGA_STATUS_OK) {
            scheduler_fail(scheduler, status);
            return status;
        }
        scheduler->prompt_index = scheduler->prompt_len;
        scheduler->current_token = scheduler->prompt_tokens[scheduler->prompt_len - 1U];
        scheduler->layer_id = 0U;
        scheduler->state = FPGA_SCHED_PREFILL_LAYER;
        return FPGA_STATUS_OK;

    case FPGA_SCHED_PREFILL_LAYER:
        status = fpga_runtime_run_qwen_layer_block_local(
            runtime,
            scheduler->layer_id,
            scheduler->prompt_len,
            0U,
            scheduler->prompt_len,
            1U,
            scheduler->prompt_len > 1U ? 1U : 0U,
            &time_us);
        scheduler->last_hw_time_us = time_us;
        scheduler->last_total_time_us = time_us;
        scheduler->job_total_time_us += time_us;
        scheduler_record_step(scheduler, state_before, status, time_us);
        if (status != FPGA_STATUS_OK) {
            scheduler_fail(scheduler, status);
            return status;
        }
        if (scheduler->layer_id + 1U < FPGA_QWEN_LAYER_COUNT) {
            scheduler->layer_id++;
            return FPGA_STATUS_OK;
        }

        scheduler->cache_len = scheduler->prompt_len;
        scheduler->state = FPGA_SCHED_FINAL_HEAD;
        return FPGA_STATUS_OK;

    case FPGA_SCHED_DECODE_LAYER:
        status = fpga_runtime_run_qwen_layer_local(
            runtime,
            scheduler->layer_id,
            scheduler->cache_len,
            scheduler->cache_len + 1U,
            scheduler->cache_len == 0U ? 1U : 0U,
            &time_us);
        scheduler->last_hw_time_us = time_us;
        scheduler->last_total_time_us = time_us;
        scheduler->job_total_time_us += time_us;
        scheduler_record_step(scheduler, state_before, status, time_us);
        if (status != FPGA_STATUS_OK) {
            scheduler_fail(scheduler, status);
            return status;
        }
        if (scheduler->layer_id + 1U < FPGA_QWEN_LAYER_COUNT) {
            scheduler->layer_id++;
            return FPGA_STATUS_OK;
        }

        scheduler->cache_len++;
        scheduler->state = FPGA_SCHED_FINAL_HEAD;
        return FPGA_STATUS_OK;

    case FPGA_SCHED_DECODE_EMBED:
        status = fpga_runtime_run_embedding_local(runtime, scheduler->current_token, &time_us);
        scheduler->last_hw_time_us = time_us;
        scheduler->last_total_time_us = time_us;
        scheduler->job_total_time_us += time_us;
        scheduler_record_step(scheduler, state_before, status, time_us);
        if (status != FPGA_STATUS_OK) {
            scheduler_fail(scheduler, status);
            return status;
        }
        scheduler->layer_id = 0U;
        scheduler->state = FPGA_SCHED_DECODE_LAYER;
        return FPGA_STATUS_OK;

    case FPGA_SCHED_FINAL_HEAD:
        status = fpga_runtime_run_final_head_local(runtime, &selected_token, &time_us);
        scheduler->last_hw_time_us = time_us;
        scheduler->last_total_time_us = time_us;
        scheduler->job_total_time_us += time_us;
        scheduler_record_step(scheduler, state_before, status, time_us);
        if (status != FPGA_STATUS_OK) {
            scheduler_fail(scheduler, status);
            return status;
        }
        if (scheduler->generated_len >= FPGA_SCHEDULER_MAX_TOTAL_TOKENS) {
            scheduler_fail(scheduler, FPGA_STATUS_SEQUENCE_LIMIT);
            return FPGA_STATUS_SEQUENCE_LIMIT;
        }
        scheduler->generated_tokens[scheduler->generated_len++] = selected_token;
        scheduler->current_token = selected_token;
        scheduler->last_selected_token = selected_token;
        if ((scheduler->stop_token_id != FPGA_RUN_GENERATE_STOP_DISABLED &&
             selected_token == scheduler->stop_token_id) ||
            scheduler->generated_len >= scheduler->max_new_tokens) {
            scheduler->state = FPGA_SCHED_COMPLETE;
            scheduler->busy = 0U;
            scheduler->response_ready = 1U;
#ifdef XILINX_STANDALONE
            xil_printf(
                "[SCHED] complete generated=%lu cache_len=%lu total_us=%lu\r\n",
                (unsigned long)scheduler->generated_len,
                (unsigned long)scheduler->cache_len,
                (unsigned long)scheduler->job_total_time_us);
#endif
        } else {
            scheduler->state = FPGA_SCHED_DECODE_EMBED;
        }
        return FPGA_STATUS_OK;

    case FPGA_SCHED_IDLE:
    case FPGA_SCHED_COMPLETE:
    case FPGA_SCHED_ERROR:
    default:
        return scheduler->result_status;
    }
}

uint32_t fpga_scheduler_is_busy(const fpga_scheduler_t *scheduler)
{
    return scheduler != 0 && scheduler->busy != 0U ? 1U : 0U;
}

uint32_t fpga_scheduler_response_ready(const fpga_scheduler_t *scheduler)
{
    return scheduler != 0 && scheduler->response_ready != 0U ? 1U : 0U;
}

fpga_status_t fpga_scheduler_build_response(
    const fpga_scheduler_t *scheduler,
    uint8_t *payload,
    uint32_t capacity,
    uint32_t *bytes_written)
{
    fpga_generate_response_payload_t response;
    fpga_generate_debug_trace_t trace;
    uint32_t output_bytes;
    uint32_t trace_bytes;

    if (scheduler == 0 || payload == 0 || bytes_written == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    output_bytes = scheduler->generated_len * sizeof(uint32_t);
    trace_bytes = scheduler->debug_trace_enabled != 0U ? sizeof(trace) : 0U;
    if (capacity < sizeof(response) + output_bytes + trace_bytes) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    response.magic = FPGA_RUN_GENERATE_MAGIC;
    response.state = scheduler->state;
    response.prompt_len = scheduler->prompt_len;
    response.generated_len = scheduler->generated_len;
    response.cache_len = scheduler->cache_len;
    response.error_layer = scheduler->error_layer;
    response.error_state = scheduler->error_state;
    response.output_bytes = output_bytes;
    memcpy(payload, &response, sizeof(response));
    if (output_bytes != 0U) {
        memcpy(payload + sizeof(response), scheduler->generated_tokens, output_bytes);
    }
    *bytes_written = sizeof(response) + output_bytes;
    if (trace_bytes != 0U) {
        memset(&trace, 0, sizeof(trace));
        trace.magic = FPGA_RUN_GENERATE_TRACE_MAGIC;
        trace.version = FPGA_RUN_GENERATE_TRACE_VERSION;
        trace.bytes = sizeof(trace);
        trace.step_count = scheduler->step_count;
        trace.last_state = scheduler->last_state;
        trace.last_layer = scheduler->layer_id;
        trace.last_token = scheduler->last_token;
        trace.last_selected_token = scheduler->last_selected_token;
        memcpy(trace.state_count, scheduler->state_count, sizeof(trace.state_count));
        memcpy(trace.state_time_us, scheduler->state_time_us, sizeof(trace.state_time_us));
        memcpy(trace.module_count, scheduler->module_count, sizeof(trace.module_count));
        memcpy(trace.module_time_us, scheduler->module_time_us, sizeof(trace.module_time_us));
        memcpy(payload + *bytes_written, &trace, sizeof(trace));
        *bytes_written += sizeof(trace);
    }
    return FPGA_STATUS_OK;
}

void fpga_scheduler_release(fpga_scheduler_t *scheduler)
{
    fpga_scheduler_init(scheduler);
}

void fpga_scheduler_abort(fpga_scheduler_t *scheduler)
{
    if (scheduler == 0) {
        return;
    }
    fpga_scheduler_init(scheduler);
}
