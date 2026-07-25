#include "op_kv_cache.h"

#include <string.h>

#include "fpga_platform_config.h"
#include "ip_registry.h"

#define KV_GQA_LAYERS 24U
#define KV_GQA_Q_HEADS 14U
#define KV_GQA_KV_HEADS 2U
#define KV_GQA_HEAD_DIM 64U
#define KV_GQA_MAX_SEQ 2048U
#define KV_GQA_MAX_UPDATE_TOKENS 64U
#define KV_GQA_ELEMENT_BYTES 2U
#define KV_GQA_FLAG_RESET_SESSION 1U
#define KV_GQA_FLAG_DEBUG_REPEAT 2U
#define KV_GQA_INPUT_WORDS (KV_GQA_KV_HEADS * KV_GQA_MAX_UPDATE_TOKENS * KV_GQA_HEAD_DIM)
#define KV_GQA_DEBUG_WORDS (KV_GQA_Q_HEADS * KV_GQA_MAX_UPDATE_TOKENS * KV_GQA_HEAD_DIM)
#define KV_GQA_INPUT_BYTES (KV_GQA_INPUT_WORDS * KV_GQA_ELEMENT_BYTES)
#define KV_GQA_DEBUG_BYTES (KV_GQA_DEBUG_WORDS * KV_GQA_ELEMENT_BYTES)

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
#define KV_GQA_IP_TIMEOUT_POLLS 100000000U

#if defined(__GNUC__)
#define FPGA_ALIGNED(bytes) __attribute__((aligned(bytes)))
#else
#define FPGA_ALIGNED(bytes)
#endif

#ifdef XILINX_STANDALONE
#include "xil_cache.h"
#include "xil_io.h"
#include "xil_printf.h"

static uint16_t k_input_staged[KV_GQA_INPUT_WORDS] FPGA_ALIGNED(FPGA_BUFFER_ALIGNMENT);
static uint16_t v_input_staged[KV_GQA_INPUT_WORDS] FPGA_ALIGNED(FPGA_BUFFER_ALIGNMENT);
static uint16_t k_debug_staged[KV_GQA_DEBUG_WORDS] FPGA_ALIGNED(FPGA_BUFFER_ALIGNMENT);
static uint16_t v_debug_staged[KV_GQA_DEBUG_WORDS] FPGA_ALIGNED(FPGA_BUFFER_ALIGNMENT);
static uint32_t cache_len_out FPGA_ALIGNED(FPGA_BUFFER_ALIGNMENT);
static uint32_t ip_status_out FPGA_ALIGNED(FPGA_BUFFER_ALIGNMENT);
static uint32_t status_unwritten_warned;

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

    memset(destination, 0, KV_GQA_INPUT_BYTES);
    for (head = 0U; head < KV_GQA_KV_HEADS; ++head) {
        memcpy(
            &destination[head * KV_GQA_MAX_UPDATE_TOKENS * KV_GQA_HEAD_DIM],
            source + head * bytes_per_head,
            bytes_per_head);
    }
}
#endif

fpga_status_t op_kv_cache_update_run(
    const fpga_buffer_t *k_input,
    const fpga_buffer_t *v_input,
    fpga_buffer_t *k_debug,
    fpga_buffer_t *v_debug,
    kv_cache_params_t *params)
{
#ifdef XILINX_STANDALONE
    uint32_t polls;
    const uint32_t emit_repeated = (params != 0 && (params->flags & KV_GQA_FLAG_DEBUG_REPEAT) != 0U) ? 1U : 0U;
    uint32_t debug_bytes;
    const fpga_ip_entry_t *ip = fpga_ip_get(FPGA_IP_KV_CACHE);
    uint32_t control_base;
    uint32_t control_r_base;
    uint32_t expected_cache_len;

    if (k_input == 0 || v_input == 0 || k_debug == 0 || v_debug == 0 || params == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (ip == 0 || ip->available == 0U || ip->baseaddr == 0U || FPGA_KV_CACHE_CONTROL_R_BASEADDR == 0U) {
        return FPGA_STATUS_UNSUPPORTED;
    }
    if (params->layer_id >= KV_GQA_LAYERS ||
        params->token_count == 0U ||
        params->token_count > KV_GQA_MAX_UPDATE_TOKENS ||
        params->start_pos + params->token_count > KV_GQA_MAX_SEQ) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if ((params->flags & KV_GQA_FLAG_RESET_SESSION) != 0U && params->start_pos != 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (emit_repeated != 0U && params->start_pos + params->token_count > KV_GQA_MAX_UPDATE_TOKENS) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    expected_cache_len = params->start_pos + params->token_count;
    debug_bytes = KV_GQA_Q_HEADS * (params->start_pos + params->token_count) * KV_GQA_HEAD_DIM * KV_GQA_ELEMENT_BYTES;
    if (emit_repeated != 0U && (debug_bytes > k_debug->bytes || debug_bytes > v_debug->bytes)) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    control_base = (uint32_t)ip->baseaddr;
    control_r_base = (uint32_t)FPGA_KV_CACHE_CONTROL_R_BASEADDR;

    stage_compact_kv_input(k_input_staged, (const uint8_t *)k_input->addr, params->token_count);
    stage_compact_kv_input(v_input_staged, (const uint8_t *)v_input->addr, params->token_count);
    cache_len_out = 0U;
    ip_status_out = 0xFFFFFFFFU;

    Xil_DCacheFlushRange((UINTPTR)k_input_staged, KV_GQA_INPUT_BYTES);
    Xil_DCacheFlushRange((UINTPTR)v_input_staged, KV_GQA_INPUT_BYTES);
    Xil_DCacheFlushRange((UINTPTR)&cache_len_out, sizeof(cache_len_out));
    Xil_DCacheFlushRange((UINTPTR)&ip_status_out, sizeof(ip_status_out));
    if (emit_repeated != 0U) {
        Xil_DCacheFlushRange((UINTPTR)k_debug_staged, KV_GQA_DEBUG_BYTES);
        Xil_DCacheFlushRange((UINTPTR)v_debug_staged, KV_GQA_DEBUG_BYTES);
    }

    write_addr64(control_r_base, KV_CTRL_R_K_INPUT, (UINTPTR)k_input_staged);
    write_addr64(control_r_base, KV_CTRL_R_V_INPUT, (UINTPTR)v_input_staged);
    write_addr64(control_r_base, KV_CTRL_R_K_CACHE, (UINTPTR)KV_GQA_PL_DDR_K_BASEADDR);
    write_addr64(control_r_base, KV_CTRL_R_V_CACHE, (UINTPTR)KV_GQA_PL_DDR_V_BASEADDR);
    write_addr64(control_r_base, KV_CTRL_R_K_DEBUG, (UINTPTR)k_debug_staged);
    write_addr64(control_r_base, KV_CTRL_R_V_DEBUG, (UINTPTR)v_debug_staged);
    write_addr64(control_r_base, KV_CTRL_R_CACHE_LEN, (UINTPTR)&cache_len_out);
    write_addr64(control_r_base, KV_CTRL_R_STATUS, (UINTPTR)&ip_status_out);
    Xil_Out32(control_base + KV_CTRL_LAYER_ID, params->layer_id);
    Xil_Out32(control_base + KV_CTRL_START_POS, params->start_pos);
    Xil_Out32(control_base + KV_CTRL_TOKEN_COUNT, params->token_count);
    Xil_Out32(control_base + KV_CTRL_EMIT_REPEATED, emit_repeated);

    Xil_Out32(control_base + KV_CTRL_AP_CTRL, 1U);
    for (polls = 0U; polls < KV_GQA_IP_TIMEOUT_POLLS; ++polls) {
        if ((Xil_In32(control_base + KV_CTRL_AP_CTRL) & 0x2U) != 0U) {
            break;
        }
    }
    if (polls == KV_GQA_IP_TIMEOUT_POLLS) {
        return FPGA_STATUS_TIMEOUT;
    }

    Xil_DCacheInvalidateRange((UINTPTR)&cache_len_out, sizeof(cache_len_out));
    Xil_DCacheInvalidateRange((UINTPTR)&ip_status_out, sizeof(ip_status_out));
    params->cache_len = cache_len_out;
    if (cache_len_out != expected_cache_len) {
        xil_printf("ERROR: KV/GQA cache_len=%lu expected=%lu layer=%lu start=%lu tokens=%lu emit=%lu status=%lu\r\n",
                   (unsigned long)cache_len_out,
                   (unsigned long)expected_cache_len,
                   (unsigned long)params->layer_id,
                   (unsigned long)params->start_pos,
                   (unsigned long)params->token_count,
                   (unsigned long)emit_repeated,
                   (unsigned long)ip_status_out);
        return FPGA_STATUS_ERROR;
    }
    if (ip_status_out == 0xFFFFFFFFU) {
        if (status_unwritten_warned == 0U) {
            xil_printf("WARN: KV/GQA IP status not written; accepting cache_len check as success\r\n");
            status_unwritten_warned = 1U;
        }
    } else if (ip_status_out != 0U) {
        xil_printf("ERROR: KV/GQA IP status=%lu layer=%lu start=%lu tokens=%lu emit=%lu cache_len=%lu ctrl=0x%08lx ctrl_r=0x%08lx\r\n",
                   (unsigned long)ip_status_out,
                   (unsigned long)params->layer_id,
                   (unsigned long)params->start_pos,
                   (unsigned long)params->token_count,
                   (unsigned long)emit_repeated,
                   (unsigned long)cache_len_out,
                   (unsigned long)control_base,
                   (unsigned long)control_r_base);
        return FPGA_STATUS_ERROR;
    }
    if (emit_repeated != 0U) {
        Xil_DCacheInvalidateRange((UINTPTR)k_debug_staged, debug_bytes);
        Xil_DCacheInvalidateRange((UINTPTR)v_debug_staged, debug_bytes);
        memcpy(k_debug->addr, k_debug_staged, debug_bytes);
        memcpy(v_debug->addr, v_debug_staged, debug_bytes);
    }
    return FPGA_STATUS_OK;
#else
    (void)k_input;
    (void)v_input;
    (void)k_debug;
    (void)v_debug;
    (void)params;
    return FPGA_STATUS_UNSUPPORTED;
#endif
}
