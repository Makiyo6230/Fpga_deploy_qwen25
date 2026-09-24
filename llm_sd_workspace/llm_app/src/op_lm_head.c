#include "op_lm_head.h"

#include <string.h>

#include "fpga_platform_config.h"
#include "fpga_model_memory_map.h"
#include "ip_registry.h"

#define LM_HEAD_CTRL_AP_CTRL 0x00U
#define LM_HEAD_CTRL_HIDDEN 0x10U
#define LM_HEAD_CTRL_WEIGHT 0x1CU
#define LM_HEAD_CTRL_HISTORY_BITMAP 0x28U
#define LM_HEAD_CTRL_RAW_LOGITS 0x34U
#define LM_HEAD_CTRL_HIDDEN_SIZE 0x40U
#define LM_HEAD_CTRL_VOCAB_SIZE 0x48U
#define LM_HEAD_CTRL_WRITE_LOGITS 0x50U
#define LM_HEAD_CTRL_ENABLE_REPETITION_PENALTY 0x58U
#define LM_HEAD_CTRL_REPETITION_PENALTY 0x60U
#define LM_HEAD_CTRL_SELECTED_TOKEN 0x68U
#define LM_HEAD_CTRL_SELECTED_TOKEN_CTRL 0x6CU
#define LM_HEAD_CTRL_SELECTED_SCORE 0x78U
#define LM_HEAD_CTRL_SELECTED_SCORE_CTRL 0x7CU
#define LM_HEAD_IP_TIMEOUT_POLLS 100000000U

typedef struct {
    uint8_t ready;
    uint8_t upload_active;
    uint64_t total_bytes;
    uint64_t next_offset;
    uint32_t hidden_size;
    uint32_t vocab_size;
} lm_head_weight_state_internal_t;

static lm_head_weight_state_internal_t g_weight_state;

#ifdef XILINX_STANDALONE
#include "xil_cache.h"
#include "xil_io.h"
#include "xil_printf.h"

static void write_addr64(uint32_t base, uint32_t offset, uintptr_t address)
{
    const uint64_t value = (uint64_t)address;
    Xil_Out32(base + offset, (uint32_t)value);
    Xil_Out32(base + offset + 4U, (uint32_t)(value >> 32));
}

static int valid_shape(uint32_t hidden_size, uint32_t vocab_size)
{
    return hidden_size == LM_HEAD_HIDDEN_SIZE && vocab_size == LM_HEAD_VOCAB_SIZE;
}
#endif

void op_lm_head_get_state(lm_head_state_t *state)
{
    if (state == 0) {
        return;
    }
    state->ready = (uint32_t)g_weight_state.ready;
    state->upload_active = (uint32_t)g_weight_state.upload_active;
    state->hidden_size = g_weight_state.hidden_size;
    state->vocab_size = g_weight_state.vocab_size;
    state->total_bytes = g_weight_state.total_bytes;
    state->next_offset = g_weight_state.next_offset;
}

void *op_lm_head_weight_storage_addr(void)
{
#ifdef XILINX_STANDALONE
    return (void *)(uintptr_t)FPGA_MODEL_SHARED_BASE_ADDR;
#else
    return 0;
#endif
}

uint64_t op_lm_head_weight_storage_bytes(void)
{
    return FPGA_MODEL_SHARED_BYTES;
}

fpga_status_t op_lm_head_load_weight(
    const fpga_buffer_t *chunk,
    lm_head_weight_params_t *params)
{
#ifdef XILINX_STANDALONE
    uint8_t *destination;

    if (chunk == 0 || chunk->addr == 0 || params == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (!valid_shape(params->hidden_size, params->vocab_size) ||
        params->total_bytes != LM_HEAD_WEIGHT_BYTES ||
        op_lm_head_weight_storage_bytes() != (uint64_t)LM_HEAD_WEIGHT_BYTES ||
        fpga_model_memory_map_validate() != FPGA_STATUS_OK ||
        chunk->bytes == 0U ||
        params->offset + chunk->bytes > params->total_bytes) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    if ((params->flags & LM_HEAD_FLAG_FIRST_CHUNK) != 0U) {
        g_weight_state.ready = 0U;
        g_weight_state.upload_active = 1U;
        g_weight_state.total_bytes = params->total_bytes;
        g_weight_state.next_offset = 0ULL;
        g_weight_state.hidden_size = params->hidden_size;
        g_weight_state.vocab_size = params->vocab_size;
    }

    if (g_weight_state.upload_active == 0U ||
        g_weight_state.total_bytes != params->total_bytes ||
        g_weight_state.hidden_size != params->hidden_size ||
        g_weight_state.vocab_size != params->vocab_size ||
        g_weight_state.next_offset != params->offset) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    destination = (uint8_t *)(uintptr_t)(FPGA_MODEL_SHARED_BASE_ADDR + params->offset);
    memcpy(destination, chunk->addr, chunk->bytes);
    Xil_DCacheFlushRange((UINTPTR)destination, (u32)chunk->bytes);
    g_weight_state.next_offset += chunk->bytes;

    if ((params->flags & LM_HEAD_FLAG_LAST_CHUNK) != 0U) {
        if (g_weight_state.next_offset != g_weight_state.total_bytes) {
            return FPGA_STATUS_BAD_REQUEST;
        }
        g_weight_state.upload_active = 0U;
        g_weight_state.ready = 1U;
    }

    return FPGA_STATUS_OK;
#else
    (void)chunk;
    (void)params;
    return FPGA_STATUS_UNSUPPORTED;
#endif
}

fpga_status_t op_lm_head_run(
    const fpga_buffer_t *hidden,
    const fpga_buffer_t *history,
    fpga_buffer_t *logits,
    lm_head_params_t *params)
{
#ifdef XILINX_STANDALONE
    const fpga_ip_entry_t *ip = fpga_ip_get(FPGA_IP_LM_HEAD);
    uint32_t control_base;
    uint32_t polls;
    const uint32_t write_logits =
        (params != 0 && (params->flags & LM_HEAD_FLAG_WANT_LOGITS) != 0U) ? 1U : 0U;
    const uint32_t enable_penalty =
        (params != 0 && (params->flags & LM_HEAD_FLAG_ENABLE_REPETITION_PENALTY) != 0U) ? 1U : 0U;

    if (hidden == 0 || history == 0 || logits == 0 || params == 0 ||
        hidden->addr == 0 || logits->addr == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    params->status = LM_HEAD_STATUS_ERROR;
    params->selected_token = 0U;
    params->selected_score_bits = 0U;
    params->logits_bytes = 0U;

    if (!valid_shape(params->hidden_size, params->vocab_size) ||
        hidden->bytes != LM_HEAD_HIDDEN_BYTES ||
        logits->bytes < LM_HEAD_LOGITS_BYTES) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (enable_penalty != 0U) {
        if (history->addr == 0 ||
            params->history_words != LM_HEAD_HISTORY_WORDS ||
            history->bytes < LM_HEAD_HISTORY_BYTES) {
            return FPGA_STATUS_BAD_REQUEST;
        }
    } else if (params->history_words != 0U &&
               (history->addr == 0 ||
                params->history_words != LM_HEAD_HISTORY_WORDS ||
                history->bytes < LM_HEAD_HISTORY_BYTES)) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    if (g_weight_state.ready == 0U) {
        params->status = LM_HEAD_STATUS_NOT_READY;
        return FPGA_STATUS_OK;
    }
    if (ip == 0 || ip->available == 0U || ip->baseaddr == 0U) {
        return FPGA_STATUS_UNSUPPORTED;
    }

    control_base = (uint32_t)ip->baseaddr;
    fpga_flush_buffer(hidden);
    if (params->history_words != 0U) {
        fpga_flush_buffer(history);
    }
    if (write_logits != 0U) {
        fpga_flush_buffer(logits);
        fpga_invalidate_buffer(logits);
    }

    write_addr64(control_base, LM_HEAD_CTRL_HIDDEN, (uintptr_t)hidden->addr);
    write_addr64(control_base, LM_HEAD_CTRL_WEIGHT, (uintptr_t)op_lm_head_weight_storage_addr());
    write_addr64(
        control_base,
        LM_HEAD_CTRL_HISTORY_BITMAP,
        (params->history_words != 0U && history->addr != 0) ? (uintptr_t)history->addr : (uintptr_t)hidden->addr);
    write_addr64(control_base, LM_HEAD_CTRL_RAW_LOGITS, (uintptr_t)logits->addr);
    Xil_Out32(control_base + LM_HEAD_CTRL_HIDDEN_SIZE, params->hidden_size);
    Xil_Out32(control_base + LM_HEAD_CTRL_VOCAB_SIZE, params->vocab_size);
    Xil_Out32(control_base + LM_HEAD_CTRL_WRITE_LOGITS, write_logits);
    Xil_Out32(control_base + LM_HEAD_CTRL_ENABLE_REPETITION_PENALTY, enable_penalty);
    Xil_Out32(control_base + LM_HEAD_CTRL_REPETITION_PENALTY, params->repetition_penalty_bits);

    Xil_Out32(control_base + LM_HEAD_CTRL_AP_CTRL, 1U);
    for (polls = 0U; polls < LM_HEAD_IP_TIMEOUT_POLLS; ++polls) {
        if ((Xil_In32(control_base + LM_HEAD_CTRL_AP_CTRL) & 0x2U) != 0U) {
            break;
        }
    }
    if (polls == LM_HEAD_IP_TIMEOUT_POLLS) {
        return FPGA_STATUS_TIMEOUT;
    }

    if ((Xil_In32(control_base + LM_HEAD_CTRL_SELECTED_TOKEN_CTRL) & 0x1U) == 0U ||
        (Xil_In32(control_base + LM_HEAD_CTRL_SELECTED_SCORE_CTRL) & 0x1U) == 0U) {
        xil_printf("ERROR: LM_HEAD selected output valid bits were not set\r\n");
        return FPGA_STATUS_ERROR;
    }

    params->selected_token = Xil_In32(control_base + LM_HEAD_CTRL_SELECTED_TOKEN);
    params->selected_score_bits = Xil_In32(control_base + LM_HEAD_CTRL_SELECTED_SCORE);
    params->status = LM_HEAD_STATUS_OK;
    if (write_logits != 0U) {
        fpga_invalidate_buffer(logits);
        params->logits_bytes = LM_HEAD_LOGITS_BYTES;
    }
    return FPGA_STATUS_OK;
#else
    (void)hidden;
    (void)history;
    (void)logits;
    (void)params;
    return FPGA_STATUS_UNSUPPORTED;
#endif
}
