#include "op_kv_gqa_ddr.h"

#include <string.h>

#include "xil_cache.h"
#include "xil_io.h"
#include "xtime_l.h"

#define KV_GQA_IP_TIMEOUT_POLLS 100000000U

/* HLS control register offsets from xqwen_kv_gqa_ddr_hw.h. */
#define KV_CTRL_AP_CTRL 0x00U
#define KV_CTRL_LAYER_ID 0x10U
#define KV_CTRL_START_POS 0x18U
#define KV_CTRL_TOKEN_COUNT 0x20U
#define KV_CTRL_EMIT_REPEATED 0x28U
#define KV_CTRL_R_K_INPUT 0x10U
#define KV_CTRL_R_V_INPUT 0x1CU
#define KV_CTRL_R_K_CACHE 0x28U
#define KV_CTRL_R_V_CACHE 0x34U
#define KV_CTRL_R_K_DEBUG 0x40U
#define KV_CTRL_R_V_DEBUG 0x4CU
#define KV_CTRL_R_CACHE_LEN 0x58U
#define KV_CTRL_R_STATUS 0x64U

static uint16_t k_input_buf[KV_GQA_INPUT_WORDS] __attribute__((aligned(64)));
static uint16_t v_input_buf[KV_GQA_INPUT_WORDS] __attribute__((aligned(64)));
static uint16_t k_debug_buf[KV_GQA_DEBUG_WORDS] __attribute__((aligned(64)));
static uint16_t v_debug_buf[KV_GQA_DEBUG_WORDS] __attribute__((aligned(64)));
static uint32_t cache_len_out __attribute__((aligned(64)));
static uint32_t ip_status_out __attribute__((aligned(64)));

static uint32_t ticks_to_us32(XTime ticks)
{
    const uint64_t us = ((uint64_t)ticks * 1000000ULL) / (uint64_t)COUNTS_PER_SECOND;
    return us > 0xFFFFFFFFULL ? 0xFFFFFFFFU : (uint32_t)us;
}

static void write_addr64(uint32_t base, uint32_t offset, UINTPTR address)
{
    const uint64_t value = (uint64_t)address;
    Xil_Out32(base + offset, (uint32_t)value);
    Xil_Out32(base + offset + 4U, (uint32_t)(value >> 32));
}

static void stage_compact_kv_input(uint16_t *destination, const uint8_t *source, uint32_t token_count)
{
    const uint32_t words_per_head = token_count * KV_GQA_HEAD_DIM;
    const uint32_t bytes_per_head = words_per_head * KV_GQA_ELEMENT_BYTES;
    uint32_t head;

    memset(destination, 0, KV_GQA_MAX_INPUT_BYTES);
    for (head = 0U; head < KV_GQA_KV_HEADS; ++head) {
        memcpy(
            &destination[head * KV_GQA_MAX_UPDATE_TOKENS * KV_GQA_HEAD_DIM],
            source + head * bytes_per_head,
            bytes_per_head);
    }
}

int op_kv_gqa_ddr_init(void)
{
    return 0;
}

int op_kv_gqa_ddr_run(
    const op_kv_gqa_ddr_params_t *params,
    const uint8_t *k_payload,
    const uint8_t *v_payload,
    op_kv_gqa_ddr_result_t *result)
{
    XTime hw_start;
    XTime hw_end;
    uint32_t polls;
    const uint32_t emit_repeated = (params->flags & KV_GQA_FLAG_DEBUG_REPEAT) != 0U;

    stage_compact_kv_input(k_input_buf, k_payload, params->token_count);
    stage_compact_kv_input(v_input_buf, v_payload, params->token_count);
    cache_len_out = 0U;
    ip_status_out = 0xFFFFFFFFU;

    Xil_DCacheFlushRange((UINTPTR)k_input_buf, KV_GQA_MAX_INPUT_BYTES);
    Xil_DCacheFlushRange((UINTPTR)v_input_buf, KV_GQA_MAX_INPUT_BYTES);
    Xil_DCacheFlushRange((UINTPTR)&cache_len_out, sizeof(cache_len_out));
    Xil_DCacheFlushRange((UINTPTR)&ip_status_out, sizeof(ip_status_out));
    if (emit_repeated != 0U) {
        Xil_DCacheFlushRange((UINTPTR)k_debug_buf, KV_GQA_MAX_DEBUG_BYTES / 2U);
        Xil_DCacheFlushRange((UINTPTR)v_debug_buf, KV_GQA_MAX_DEBUG_BYTES / 2U);
    }

    write_addr64(KV_GQA_CONTROL_R_BASEADDR, KV_CTRL_R_K_INPUT, (UINTPTR)k_input_buf);
    write_addr64(KV_GQA_CONTROL_R_BASEADDR, KV_CTRL_R_V_INPUT, (UINTPTR)v_input_buf);
    write_addr64(KV_GQA_CONTROL_R_BASEADDR, KV_CTRL_R_K_CACHE, (UINTPTR)KV_GQA_PL_DDR_K_BASEADDR);
    write_addr64(KV_GQA_CONTROL_R_BASEADDR, KV_CTRL_R_V_CACHE, (UINTPTR)KV_GQA_PL_DDR_V_BASEADDR);
    write_addr64(KV_GQA_CONTROL_R_BASEADDR, KV_CTRL_R_K_DEBUG, (UINTPTR)k_debug_buf);
    write_addr64(KV_GQA_CONTROL_R_BASEADDR, KV_CTRL_R_V_DEBUG, (UINTPTR)v_debug_buf);
    write_addr64(KV_GQA_CONTROL_R_BASEADDR, KV_CTRL_R_CACHE_LEN, (UINTPTR)&cache_len_out);
    write_addr64(KV_GQA_CONTROL_R_BASEADDR, KV_CTRL_R_STATUS, (UINTPTR)&ip_status_out);
    Xil_Out32(KV_GQA_CONTROL_BASEADDR + KV_CTRL_LAYER_ID, params->layer_id);
    Xil_Out32(KV_GQA_CONTROL_BASEADDR + KV_CTRL_START_POS, params->start_pos);
    Xil_Out32(KV_GQA_CONTROL_BASEADDR + KV_CTRL_TOKEN_COUNT, params->token_count);
    Xil_Out32(KV_GQA_CONTROL_BASEADDR + KV_CTRL_EMIT_REPEATED, emit_repeated);

    XTime_GetTime(&hw_start);
    Xil_Out32(KV_GQA_CONTROL_BASEADDR + KV_CTRL_AP_CTRL, 1U);
    for (polls = 0U; polls < KV_GQA_IP_TIMEOUT_POLLS; ++polls) {
        if ((Xil_In32(KV_GQA_CONTROL_BASEADDR + KV_CTRL_AP_CTRL) & 0x2U) != 0U) {
            break;
        }
    }
    XTime_GetTime(&hw_end);
    result->hw_time_us = ticks_to_us32(hw_end - hw_start);
    if (polls == KV_GQA_IP_TIMEOUT_POLLS) {
        return -1;
    }

    Xil_DCacheInvalidateRange((UINTPTR)&cache_len_out, sizeof(cache_len_out));
    Xil_DCacheInvalidateRange((UINTPTR)&ip_status_out, sizeof(ip_status_out));
    result->cache_len = cache_len_out;
    if (ip_status_out != 0U) {
        return -2;
    }

    result->debug_bytes = 0U;
    result->k_debug_payload = 0;
    result->v_debug_payload = 0;
    if (emit_repeated != 0U) {
        result->debug_bytes =
            2U * KV_GQA_Q_HEADS * result->cache_len * KV_GQA_HEAD_DIM * KV_GQA_ELEMENT_BYTES;
        Xil_DCacheInvalidateRange((UINTPTR)k_debug_buf, result->debug_bytes / 2U);
        Xil_DCacheInvalidateRange((UINTPTR)v_debug_buf, result->debug_bytes / 2U);
        result->k_debug_payload = (const uint8_t *)k_debug_buf;
        result->v_debug_payload = (const uint8_t *)v_debug_buf;
    }
    return 0;
}
