/*
 * Replace the Vitis lwip_echo_server src/echo.c with this file.
 *
 * Generic framework protocol, little-endian:
 * request  = 8B "OFQWNRQ1" + u64 request_id + u32 opcode + u32 flags
 *          + u32 payload_bytes + u32 reserved0 + payload
 * response = 8B "OFQWNRP1" + u64 request_id + u32 status + u32 payload_bytes
 *          + u32 hw_time_us + u32 total_time_us + payload_or_error
 *
 * Supported opcodes in this bring-up server:
 *   0 = PING
 *   1 = RUN_RMSNORM
 *   13 = RUN_KV_CACHE_UPDATE
 *
 * RUN_RMSNORM payload:
 *   u32 row_count + u32 hidden_size + u32 eps_bits + u32 input_bytes
 *   + u32 weight_bytes + input_bf16[row_count * 896] + weight_bf16[896]
 *
 * RUN_KV_CACHE_UPDATE payload:
 *   u32 layer_id + u32 start_pos + u32 token_count + u32 k_bytes
 *   + u32 v_bytes + u32 flags + K_bf16[2 * T * 64] + V_bf16[2 * T * 64]
 * response payload:
 *   u32 cache_len + u32 debug_bytes + optional K_repeat[14 * L * 64]
 *   + V_repeat[14 * L * 64] when DEBUG_REPEAT is set.
 */

#include <stdint.h>
#include <string.h>

#include "lwip/err.h"
#include "lwip/tcp.h"
#include "xil_cache.h"
#include "xil_io.h"
#include "xil_printf.h"
#include "xparameters.h"
#include "xrmsnorm_layer0_prefill.h"
#include "xstatus.h"
#include "xtime_l.h"

#ifndef RMSNORM_DEVICE_ID
#if defined(XPAR_XRMSNORM_LAYER0_PREFILL_0_DEVICE_ID)
#define RMSNORM_DEVICE_ID XPAR_XRMSNORM_LAYER0_PREFILL_0_DEVICE_ID
#elif defined(XPAR_RMSNORM_LAYER0_PREFILL_0_DEVICE_ID)
#define RMSNORM_DEVICE_ID XPAR_RMSNORM_LAYER0_PREFILL_0_DEVICE_ID
#else
#error "Cannot find RMSNorm HLS IP device ID macro in xparameters.h"
#endif
#endif

#define QWEN_RUNTIME_PORT 50052U
#define QWEN_REQUEST_MAGIC "OFQWNRQ1"
#define QWEN_RESPONSE_MAGIC "OFQWNRP1"

#define QWEN_OP_PING 0U
#define QWEN_OP_RUN_RMSNORM 1U
#define QWEN_OP_RUN_KV_CACHE_UPDATE 13U

#define QWEN_STATUS_OK 0U
#define QWEN_STATUS_ERROR 1U
#define QWEN_STATUS_BAD_REQUEST 2U
#define QWEN_STATUS_UNSUPPORTED 3U
#define QWEN_STATUS_TIMEOUT 4U
#define QWEN_STATUS_IP_NOT_READY 5U

#define RMS_FIXED_ROWS 36U
#define RMS_HIDDEN_SIZE 896U
#define RMS_ELEMENT_BYTES 2U
#define RMS_FIXED_ELEMENTS (RMS_FIXED_ROWS * RMS_HIDDEN_SIZE)
#define RMS_INPUT_BYTES (RMS_FIXED_ELEMENTS * RMS_ELEMENT_BYTES)
#define RMS_WEIGHT_BYTES (RMS_HIDDEN_SIZE * RMS_ELEMENT_BYTES)
#define RMS_OUTPUT_BYTES (RMS_FIXED_ELEMENTS * RMS_ELEMENT_BYTES)
#define RMS_IP_TIMEOUT_POLLS 100000000U

#define KV_GQA_LAYERS 24U
#define KV_GQA_Q_HEADS 14U
#define KV_GQA_KV_HEADS 2U
#define KV_GQA_HEAD_DIM 64U
#define KV_GQA_MAX_SEQ 2048U
#define KV_GQA_MAX_UPDATE_TOKENS 64U
#define KV_GQA_ELEMENT_BYTES 2U

#ifndef KV_GQA_CONTROL_BASEADDR
#define KV_GQA_CONTROL_BASEADDR 0xB0000000U
#endif
#ifndef KV_GQA_CONTROL_R_BASEADDR
#define KV_GQA_CONTROL_R_BASEADDR 0xB0010000U
#endif
#ifndef KV_GQA_PL_DDR_K_BASEADDR
#define KV_GQA_PL_DDR_K_BASEADDR 0x00000000ULL
#endif
#ifndef KV_GQA_PL_DDR_V_BASEADDR
#define KV_GQA_PL_DDR_V_BASEADDR 0x00C00000ULL
#endif

#define KV_GQA_FLAG_RESET_SESSION 1U
#define KV_GQA_FLAG_DEBUG_REPEAT 2U
#define KV_GQA_INPUT_WORDS (KV_GQA_KV_HEADS * KV_GQA_MAX_UPDATE_TOKENS * KV_GQA_HEAD_DIM)
#define KV_GQA_DEBUG_WORDS (KV_GQA_Q_HEADS * KV_GQA_MAX_UPDATE_TOKENS * KV_GQA_HEAD_DIM)
#define KV_GQA_MAX_INPUT_BYTES (KV_GQA_INPUT_WORDS * KV_GQA_ELEMENT_BYTES)
#define KV_GQA_MAX_DEBUG_BYTES (2U * KV_GQA_DEBUG_WORDS * KV_GQA_ELEMENT_BYTES)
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

typedef struct __attribute__((packed)) {
    uint8_t magic[8];
    uint64_t request_id;
    uint32_t opcode;
    uint32_t flags;
    uint32_t payload_bytes;
    uint32_t reserved0;
} qwen_request_header_t;

typedef struct __attribute__((packed)) {
    uint8_t magic[8];
    uint64_t request_id;
    uint32_t status;
    uint32_t payload_bytes;
    uint32_t hw_time_us;
    uint32_t total_time_us;
} qwen_response_header_t;

typedef struct __attribute__((packed)) {
    uint32_t row_count;
    uint32_t hidden_size;
    uint32_t eps_bits;
    uint32_t input_bytes;
    uint32_t weight_bytes;
} rmsnorm_payload_header_t;

typedef struct __attribute__((packed)) {
    uint32_t layer_id;
    uint32_t start_pos;
    uint32_t token_count;
    uint32_t k_bytes;
    uint32_t v_bytes;
    uint32_t flags;
} kv_gqa_payload_header_t;

typedef struct __attribute__((packed)) {
    uint32_t cache_len;
    uint32_t debug_bytes;
} kv_gqa_response_payload_header_t;

#define QWEN_MAX_RMS_PAYLOAD_BYTES (sizeof(rmsnorm_payload_header_t) + RMS_INPUT_BYTES + RMS_WEIGHT_BYTES)
#define QWEN_MAX_KV_GQA_PAYLOAD_BYTES (sizeof(kv_gqa_payload_header_t) + 2U * KV_GQA_MAX_INPUT_BYTES)
#define QWEN_MAX_PAYLOAD_BYTES \
    ((QWEN_MAX_RMS_PAYLOAD_BYTES > QWEN_MAX_KV_GQA_PAYLOAD_BYTES) ? QWEN_MAX_RMS_PAYLOAD_BYTES : QWEN_MAX_KV_GQA_PAYLOAD_BYTES)
#define QWEN_MAX_KV_GQA_RESPONSE_PAYLOAD_BYTES (sizeof(kv_gqa_response_payload_header_t) + KV_GQA_MAX_DEBUG_BYTES)
#define QWEN_MAX_RESPONSE_PAYLOAD_BYTES \
    ((RMS_OUTPUT_BYTES > QWEN_MAX_KV_GQA_RESPONSE_PAYLOAD_BYTES) ? RMS_OUTPUT_BYTES : QWEN_MAX_KV_GQA_RESPONSE_PAYLOAD_BYTES)
#define QWEN_MAX_REQUEST_BYTES (sizeof(qwen_request_header_t) + QWEN_MAX_PAYLOAD_BYTES)
#define QWEN_MAX_RESPONSE_BYTES (sizeof(qwen_response_header_t) + QWEN_MAX_RESPONSE_PAYLOAD_BYTES)

typedef struct {
    uint8_t rx_buffer[QWEN_MAX_REQUEST_BYTES] __attribute__((aligned(64)));
    uint8_t tx_buffer[QWEN_MAX_RESPONSE_BYTES] __attribute__((aligned(64)));
    uint32_t rx_len;
    uint32_t expected_len;
    uint32_t tx_len;
    uint32_t tx_offset;
} qwen_tcp_session_t;

static XRmsnorm_layer0_prefill rms_ip;
static int rms_ip_ready = 0;
static qwen_tcp_session_t tcp_session;
static uint16_t input_buf[RMS_FIXED_ELEMENTS] __attribute__((aligned(64)));
static uint16_t weight_buf[RMS_HIDDEN_SIZE] __attribute__((aligned(64)));
static uint16_t output_buf[RMS_FIXED_ELEMENTS] __attribute__((aligned(64)));
static uint16_t k_input_buf[KV_GQA_INPUT_WORDS] __attribute__((aligned(64)));
static uint16_t v_input_buf[KV_GQA_INPUT_WORDS] __attribute__((aligned(64)));
static uint16_t k_debug_buf[KV_GQA_DEBUG_WORDS] __attribute__((aligned(64)));
static uint16_t v_debug_buf[KV_GQA_DEBUG_WORDS] __attribute__((aligned(64)));
static uint8_t kv_gqa_response_payload[QWEN_MAX_KV_GQA_RESPONSE_PAYLOAD_BYTES] __attribute__((aligned(64)));
static uint32_t cache_len_out __attribute__((aligned(64)));
static uint32_t ip_status_out __attribute__((aligned(64)));

static uint32_t ticks_to_us32(XTime ticks)
{
    const uint64_t us = ((uint64_t)ticks * 1000000ULL) / (uint64_t)COUNTS_PER_SECOND;
    return us > 0xFFFFFFFFULL ? 0xFFFFFFFFU : (uint32_t)us;
}

static int magic_matches(const uint8_t magic[8], const char expected[8])
{
    return memcmp(magic, expected, 8) == 0;
}

static void write_addr64(uint32_t base, uint32_t offset, UINTPTR address)
{
    const uint64_t value = (uint64_t)address;
    Xil_Out32(base + offset, (uint32_t)value);
    Xil_Out32(base + offset + 4U, (uint32_t)(value >> 32));
}

static int init_rmsnorm_ip(void)
{
    const int status = XRmsnorm_layer0_prefill_Initialize(&rms_ip, RMSNORM_DEVICE_ID);
    if (status != XST_SUCCESS) {
        xil_printf("ERROR: RMSNorm IP init failed: %d\r\n", status);
        return -1;
    }
    rms_ip_ready = 1;
    return 0;
}

static err_t send_pending(struct tcp_pcb *tpcb, qwen_tcp_session_t *session)
{
    while (session->tx_offset < session->tx_len) {
        uint32_t remaining = session->tx_len - session->tx_offset;
        u16_t chunk = tcp_sndbuf(tpcb);
        err_t err;

        if (chunk == 0U) {
            break;
        }
        if ((uint32_t)chunk > remaining) {
            chunk = (u16_t)remaining;
        }
        if (chunk > 4096U) {
            chunk = 4096U;
        }

        err = tcp_write(tpcb, &session->tx_buffer[session->tx_offset], chunk, TCP_WRITE_FLAG_COPY);
        if (err == ERR_MEM) {
            break;
        }
        if (err != ERR_OK) {
            xil_printf("ERROR: tcp_write failed: %d\r\n", err);
            return err;
        }
        session->tx_offset += chunk;
    }

    (void)tcp_output(tpcb);
    return ERR_OK;
}

static void prepare_response(
    qwen_tcp_session_t *session,
    uint64_t request_id,
    uint32_t status,
    const uint8_t *payload,
    uint32_t payload_len,
    uint32_t hw_time_us,
    uint32_t total_time_us)
{
    qwen_response_header_t header;

    memcpy(header.magic, QWEN_RESPONSE_MAGIC, 8);
    header.request_id = request_id;
    header.status = status;
    header.payload_bytes = payload_len;
    header.hw_time_us = hw_time_us;
    header.total_time_us = total_time_us;

    memcpy(session->tx_buffer, &header, sizeof(header));
    if (payload_len > 0U && payload != 0) {
        memcpy(&session->tx_buffer[sizeof(header)], payload, payload_len);
    }
    session->tx_len = sizeof(header) + payload_len;
    session->tx_offset = 0U;
}

static err_t prepare_error_and_send(
    struct tcp_pcb *tpcb,
    qwen_tcp_session_t *session,
    uint64_t request_id,
    uint32_t status,
    const char *message,
    XTime total_start)
{
    XTime total_end;
    XTime_GetTime(&total_end);
    prepare_response(
        session,
        request_id,
        status,
        (const uint8_t *)message,
        (uint32_t)strlen(message),
        0U,
        ticks_to_us32(total_end - total_start));
    return send_pending(tpcb, session);
}

static int run_rmsnorm_ip(
    uint32_t row_count,
    uint32_t eps_bits,
    const uint8_t *input_payload,
    const uint8_t *weight_payload,
    uint32_t *hw_time_us,
    uint32_t *total_time_us)
{
    XTime total_start;
    XTime total_end;
    XTime hw_start;
    XTime hw_end;
    uint32_t polls = 0U;
    const uint32_t active_input_bytes = row_count * RMS_HIDDEN_SIZE * RMS_ELEMENT_BYTES;

    if (!rms_ip_ready) {
        return -1;
    }

    XTime_GetTime(&total_start);
    memset(input_buf, 0, RMS_INPUT_BYTES);
    memset(output_buf, 0, RMS_OUTPUT_BYTES);
    memcpy(input_buf, input_payload, active_input_bytes);
    memcpy(weight_buf, weight_payload, RMS_WEIGHT_BYTES);

    Xil_DCacheFlushRange((UINTPTR)input_buf, RMS_INPUT_BYTES);
    Xil_DCacheFlushRange((UINTPTR)weight_buf, RMS_WEIGHT_BYTES);
    Xil_DCacheFlushRange((UINTPTR)output_buf, RMS_OUTPUT_BYTES);

    XRmsnorm_layer0_prefill_Set_input_r(&rms_ip, (uint64_t)(UINTPTR)input_buf);
    XRmsnorm_layer0_prefill_Set_weight(&rms_ip, (uint64_t)(UINTPTR)weight_buf);
    XRmsnorm_layer0_prefill_Set_output_r(&rms_ip, (uint64_t)(UINTPTR)output_buf);
    XRmsnorm_layer0_prefill_Set_eps(&rms_ip, eps_bits);

    XTime_GetTime(&hw_start);
    XRmsnorm_layer0_prefill_Start(&rms_ip);
    while (!XRmsnorm_layer0_prefill_IsDone(&rms_ip)) {
        ++polls;
        if (polls > RMS_IP_TIMEOUT_POLLS) {
            return -2;
        }
    }
    XTime_GetTime(&hw_end);

    Xil_DCacheInvalidateRange((UINTPTR)output_buf, RMS_OUTPUT_BYTES);
    XTime_GetTime(&total_end);

    *hw_time_us = ticks_to_us32(hw_end - hw_start);
    *total_time_us = ticks_to_us32(total_end - total_start);
    return 0;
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

static int run_kv_gqa_ip(
    const kv_gqa_payload_header_t *request,
    const uint8_t *k_payload,
    const uint8_t *v_payload,
    uint32_t *hw_time_us,
    uint32_t *cache_len,
    uint32_t *debug_bytes)
{
    XTime hw_start;
    XTime hw_end;
    uint32_t polls;
    const uint32_t emit_repeated = (request->flags & KV_GQA_FLAG_DEBUG_REPEAT) != 0U;

    stage_compact_kv_input(k_input_buf, k_payload, request->token_count);
    stage_compact_kv_input(v_input_buf, v_payload, request->token_count);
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
    Xil_Out32(KV_GQA_CONTROL_BASEADDR + KV_CTRL_LAYER_ID, request->layer_id);
    Xil_Out32(KV_GQA_CONTROL_BASEADDR + KV_CTRL_START_POS, request->start_pos);
    Xil_Out32(KV_GQA_CONTROL_BASEADDR + KV_CTRL_TOKEN_COUNT, request->token_count);
    Xil_Out32(KV_GQA_CONTROL_BASEADDR + KV_CTRL_EMIT_REPEATED, emit_repeated);

    XTime_GetTime(&hw_start);
    Xil_Out32(KV_GQA_CONTROL_BASEADDR + KV_CTRL_AP_CTRL, 1U);
    for (polls = 0U; polls < KV_GQA_IP_TIMEOUT_POLLS; ++polls) {
        if ((Xil_In32(KV_GQA_CONTROL_BASEADDR + KV_CTRL_AP_CTRL) & 0x2U) != 0U) {
            break;
        }
    }
    XTime_GetTime(&hw_end);
    *hw_time_us = ticks_to_us32(hw_end - hw_start);
    if (polls == KV_GQA_IP_TIMEOUT_POLLS) {
        return -1;
    }

    Xil_DCacheInvalidateRange((UINTPTR)&cache_len_out, sizeof(cache_len_out));
    Xil_DCacheInvalidateRange((UINTPTR)&ip_status_out, sizeof(ip_status_out));
    *cache_len = cache_len_out;
    if (ip_status_out != 0U) {
        return -2;
    }

    *debug_bytes = 0U;
    if (emit_repeated != 0U) {
        *debug_bytes = 2U * KV_GQA_Q_HEADS * (*cache_len) * KV_GQA_HEAD_DIM * KV_GQA_ELEMENT_BYTES;
        Xil_DCacheInvalidateRange((UINTPTR)k_debug_buf, *debug_bytes / 2U);
        Xil_DCacheInvalidateRange((UINTPTR)v_debug_buf, *debug_bytes / 2U);
    }
    return 0;
}

static err_t process_rmsnorm(
    struct tcp_pcb *tpcb,
    qwen_tcp_session_t *session,
    const qwen_request_header_t *request,
    const uint8_t *payload,
    XTime total_start)
{
    rmsnorm_payload_header_t rms_request;
    const uint8_t *input_payload;
    const uint8_t *weight_payload;
    uint32_t expected_input_bytes;
    uint32_t expected_payload_bytes;
    uint32_t output_bytes;
    uint32_t hw_time_us = 0U;
    uint32_t total_time_us = 0U;
    int status;

    if (request->payload_bytes < sizeof(rms_request)) {
        return prepare_error_and_send(
            tpcb, session, request->request_id, QWEN_STATUS_BAD_REQUEST, "RMSNorm payload too small", total_start);
    }

    memcpy(&rms_request, payload, sizeof(rms_request));
    if (rms_request.row_count == 0U || rms_request.row_count > RMS_FIXED_ROWS) {
        return prepare_error_and_send(
            tpcb, session, request->request_id, QWEN_STATUS_BAD_REQUEST, "row_count outside supported range", total_start);
    }
    if (rms_request.hidden_size != RMS_HIDDEN_SIZE) {
        return prepare_error_and_send(
            tpcb, session, request->request_id, QWEN_STATUS_BAD_REQUEST, "hidden_size mismatch", total_start);
    }

    expected_input_bytes = rms_request.row_count * RMS_HIDDEN_SIZE * RMS_ELEMENT_BYTES;
    expected_payload_bytes = sizeof(rms_request) + rms_request.input_bytes + rms_request.weight_bytes;
    if (rms_request.input_bytes != expected_input_bytes) {
        return prepare_error_and_send(
            tpcb, session, request->request_id, QWEN_STATUS_BAD_REQUEST, "input_bytes mismatch", total_start);
    }
    if (rms_request.weight_bytes != RMS_WEIGHT_BYTES) {
        return prepare_error_and_send(
            tpcb, session, request->request_id, QWEN_STATUS_BAD_REQUEST, "weight_bytes mismatch", total_start);
    }
    if (request->payload_bytes != expected_payload_bytes) {
        return prepare_error_and_send(
            tpcb, session, request->request_id, QWEN_STATUS_BAD_REQUEST, "payload_bytes mismatch", total_start);
    }

    input_payload = payload + sizeof(rms_request);
    weight_payload = input_payload + rms_request.input_bytes;
    status = run_rmsnorm_ip(
        rms_request.row_count,
        rms_request.eps_bits,
        input_payload,
        weight_payload,
        &hw_time_us,
        &total_time_us);
    if (status == -1) {
        return prepare_error_and_send(
            tpcb, session, request->request_id, QWEN_STATUS_IP_NOT_READY, "RMSNorm IP is not ready", total_start);
    }
    if (status == -2) {
        return prepare_error_and_send(
            tpcb, session, request->request_id, QWEN_STATUS_TIMEOUT, "RMSNorm IP timeout", total_start);
    }
    if (status != 0) {
        return prepare_error_and_send(
            tpcb, session, request->request_id, QWEN_STATUS_ERROR, "RMSNorm IP failed", total_start);
    }

    output_bytes = rms_request.row_count * RMS_HIDDEN_SIZE * RMS_ELEMENT_BYTES;
    prepare_response(
        session,
        request->request_id,
        QWEN_STATUS_OK,
        (const uint8_t *)output_buf,
        output_bytes,
        hw_time_us,
        total_time_us);
    xil_printf("runtime rmsnorm rows=%lu hw_us=%lu total_us=%lu\r\n",
               (unsigned long)rms_request.row_count,
               (unsigned long)hw_time_us,
               (unsigned long)total_time_us);
    return send_pending(tpcb, session);
}

static err_t process_kv_gqa(
    struct tcp_pcb *tpcb,
    qwen_tcp_session_t *session,
    const qwen_request_header_t *request,
    const uint8_t *payload,
    XTime total_start)
{
    kv_gqa_payload_header_t kv_request;
    kv_gqa_response_payload_header_t kv_response;
    const uint8_t *k_payload;
    const uint8_t *v_payload;
    XTime total_end;
    uint32_t expected_bytes;
    uint32_t hw_time_us = 0U;
    uint32_t total_time_us;
    uint32_t cache_len = 0U;
    uint32_t debug_bytes = 0U;
    uint32_t response_payload_len;
    int status;

    if (request->payload_bytes < sizeof(kv_request)) {
        return prepare_error_and_send(
            tpcb, session, request->request_id, QWEN_STATUS_BAD_REQUEST, "KV/GQA payload too small", total_start);
    }

    memcpy(&kv_request, payload, sizeof(kv_request));
    if (kv_request.layer_id >= KV_GQA_LAYERS ||
        kv_request.token_count == 0U ||
        kv_request.token_count > KV_GQA_MAX_UPDATE_TOKENS ||
        kv_request.start_pos + kv_request.token_count > KV_GQA_MAX_SEQ) {
        return prepare_error_and_send(
            tpcb, session, request->request_id, QWEN_STATUS_BAD_REQUEST, "KV/GQA shape outside supported range", total_start);
    }
    if ((kv_request.flags & KV_GQA_FLAG_RESET_SESSION) != 0U && kv_request.start_pos != 0U) {
        return prepare_error_and_send(
            tpcb, session, request->request_id, QWEN_STATUS_BAD_REQUEST, "KV/GQA reset requires start_pos=0", total_start);
    }
    if ((kv_request.flags & KV_GQA_FLAG_DEBUG_REPEAT) != 0U &&
        kv_request.start_pos + kv_request.token_count > KV_GQA_MAX_UPDATE_TOKENS) {
        return prepare_error_and_send(
            tpcb, session, request->request_id, QWEN_STATUS_BAD_REQUEST, "KV/GQA debug repeat exceeds buffer", total_start);
    }

    expected_bytes = KV_GQA_KV_HEADS * kv_request.token_count * KV_GQA_HEAD_DIM * KV_GQA_ELEMENT_BYTES;
    if (kv_request.k_bytes != expected_bytes || kv_request.v_bytes != expected_bytes) {
        return prepare_error_and_send(
            tpcb, session, request->request_id, QWEN_STATUS_BAD_REQUEST, "KV/GQA byte count mismatch", total_start);
    }
    if (request->payload_bytes != sizeof(kv_request) + kv_request.k_bytes + kv_request.v_bytes) {
        return prepare_error_and_send(
            tpcb, session, request->request_id, QWEN_STATUS_BAD_REQUEST, "KV/GQA payload_bytes mismatch", total_start);
    }

    k_payload = payload + sizeof(kv_request);
    v_payload = k_payload + kv_request.k_bytes;
    status = run_kv_gqa_ip(&kv_request, k_payload, v_payload, &hw_time_us, &cache_len, &debug_bytes);
    if (status == -1) {
        return prepare_error_and_send(
            tpcb, session, request->request_id, QWEN_STATUS_TIMEOUT, "KV/GQA IP timeout", total_start);
    }
    if (status != 0) {
        return prepare_error_and_send(
            tpcb, session, request->request_id, QWEN_STATUS_ERROR, "KV/GQA IP failed", total_start);
    }

    kv_response.cache_len = cache_len;
    kv_response.debug_bytes = debug_bytes;
    memcpy(kv_gqa_response_payload, &kv_response, sizeof(kv_response));
    response_payload_len = sizeof(kv_response);
    if (debug_bytes != 0U) {
        memcpy(&kv_gqa_response_payload[response_payload_len], k_debug_buf, debug_bytes / 2U);
        response_payload_len += debug_bytes / 2U;
        memcpy(&kv_gqa_response_payload[response_payload_len], v_debug_buf, debug_bytes / 2U);
        response_payload_len += debug_bytes / 2U;
    }

    XTime_GetTime(&total_end);
    total_time_us = ticks_to_us32(total_end - total_start);
    prepare_response(
        session,
        request->request_id,
        QWEN_STATUS_OK,
        kv_gqa_response_payload,
        response_payload_len,
        hw_time_us,
        total_time_us);
    xil_printf("runtime kv_gqa layer=%lu start=%lu tokens=%lu cache_len=%lu hw_us=%lu total_us=%lu\r\n",
               (unsigned long)kv_request.layer_id,
               (unsigned long)kv_request.start_pos,
               (unsigned long)kv_request.token_count,
               (unsigned long)cache_len,
               (unsigned long)hw_time_us,
               (unsigned long)total_time_us);
    return send_pending(tpcb, session);
}

static err_t process_request(struct tcp_pcb *tpcb, qwen_tcp_session_t *session)
{
    qwen_request_header_t request;
    XTime total_start;
    const uint8_t *payload;

    XTime_GetTime(&total_start);
    memcpy(&request, session->rx_buffer, sizeof(request));

    if (!magic_matches(request.magic, QWEN_REQUEST_MAGIC)) {
        return prepare_error_and_send(
            tpcb, session, request.request_id, QWEN_STATUS_BAD_REQUEST, "bad request magic", total_start);
    }
    if (request.payload_bytes > QWEN_MAX_PAYLOAD_BYTES) {
        return prepare_error_and_send(
            tpcb, session, request.request_id, QWEN_STATUS_BAD_REQUEST, "payload too large", total_start);
    }
    if (session->rx_len < sizeof(request) + request.payload_bytes) {
        return prepare_error_and_send(
            tpcb, session, request.request_id, QWEN_STATUS_BAD_REQUEST, "incomplete request", total_start);
    }

    payload = &session->rx_buffer[sizeof(request)];
    if (request.opcode == QWEN_OP_PING) {
        prepare_response(session, request.request_id, QWEN_STATUS_OK, 0, 0U, 0U, 0U);
        return send_pending(tpcb, session);
    }
    if (request.opcode == QWEN_OP_RUN_RMSNORM) {
        return process_rmsnorm(tpcb, session, &request, payload, total_start);
    }
    if (request.opcode == QWEN_OP_RUN_KV_CACHE_UPDATE) {
        return process_kv_gqa(tpcb, session, &request, payload, total_start);
    }
    return prepare_error_and_send(
        tpcb, session, request.request_id, QWEN_STATUS_UNSUPPORTED, "unsupported opcode", total_start);
}

static void update_expected_len(qwen_tcp_session_t *session)
{
    qwen_request_header_t request;
    uint32_t expected;

    if (session->expected_len != 0U || session->rx_len < sizeof(request)) {
        return;
    }

    memcpy(&request, session->rx_buffer, sizeof(request));
    expected = sizeof(request) + request.payload_bytes;
    if (request.payload_bytes > QWEN_MAX_PAYLOAD_BYTES || expected > QWEN_MAX_REQUEST_BYTES) {
        session->expected_len = sizeof(request);
        return;
    }
    session->expected_len = expected;
}

static err_t sent_callback(void *arg, struct tcp_pcb *tpcb, u16_t len)
{
    qwen_tcp_session_t *session = (qwen_tcp_session_t *)arg;
    (void)len;
    return send_pending(tpcb, session);
}

err_t recv_callback(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err)
{
    qwen_tcp_session_t *session = (qwen_tcp_session_t *)arg;
    struct pbuf *q;

    if (p == 0) {
        tcp_recv(tpcb, 0);
        tcp_sent(tpcb, 0);
        tcp_close(tpcb);
        return ERR_OK;
    }
    if (err != ERR_OK) {
        pbuf_free(p);
        return err;
    }

    tcp_recved(tpcb, p->tot_len);
    for (q = p; q != 0; q = q->next) {
        if (session->rx_len + q->len > QWEN_MAX_REQUEST_BYTES) {
            pbuf_free(p);
            return prepare_error_and_send(tpcb, session, 0ULL, QWEN_STATUS_BAD_REQUEST, "request too large", 0);
        }
        memcpy(&session->rx_buffer[session->rx_len], q->payload, q->len);
        session->rx_len += q->len;
    }
    pbuf_free(p);

    update_expected_len(session);
    if (session->expected_len != 0U && session->rx_len >= session->expected_len) {
        return process_request(tpcb, session);
    }

    return ERR_OK;
}

err_t accept_callback(void *arg, struct tcp_pcb *newpcb, err_t err)
{
    (void)arg;
    if (err != ERR_OK || newpcb == 0) {
        return ERR_VAL;
    }

    memset(&tcp_session, 0, sizeof(tcp_session));
    tcp_arg(newpcb, &tcp_session);
    tcp_recv(newpcb, recv_callback);
    tcp_sent(newpcb, sent_callback);

    return ERR_OK;
}

int transfer_data(void)
{
    return 0;
}

void print_app_header(void)
{
    xil_printf("\r\n----- Qwen2.5 FPGA runtime TCP server -----\r\n");
    xil_printf("TCP port: %lu\r\n", (unsigned long)QWEN_RUNTIME_PORT);
    xil_printf("Protocol: OFQWNRQ1/OFQWNRP1\r\n");
    xil_printf("Supported opcodes: PING, RUN_RMSNORM, RUN_KV_CACHE_UPDATE\r\n");
    xil_printf("RMSNorm legacy IP shape: rows<=%lu, hidden=%lu, bf16\r\n",
               (unsigned long)RMS_FIXED_ROWS,
               (unsigned long)RMS_HIDDEN_SIZE);
    xil_printf("KV/GQA IP shape: layers=%lu, kv_heads=%lu, q_heads=%lu, head_dim=%lu, chunk<=%lu, max_seq=%lu\r\n",
               (unsigned long)KV_GQA_LAYERS,
               (unsigned long)KV_GQA_KV_HEADS,
               (unsigned long)KV_GQA_Q_HEADS,
               (unsigned long)KV_GQA_HEAD_DIM,
               (unsigned long)KV_GQA_MAX_UPDATE_TOKENS,
               (unsigned long)KV_GQA_MAX_SEQ);
    xil_printf("KV/GQA control base: 0x%08lx / 0x%08lx, PL DDR K/V: 0x%08lx / 0x%08lx\r\n",
               (unsigned long)KV_GQA_CONTROL_BASEADDR,
               (unsigned long)KV_GQA_CONTROL_R_BASEADDR,
               (unsigned long)KV_GQA_PL_DDR_K_BASEADDR,
               (unsigned long)KV_GQA_PL_DDR_V_BASEADDR);
}

int start_application(void)
{
    struct tcp_pcb *pcb;
    err_t err;

    if (init_rmsnorm_ip() != 0) {
        return -1;
    }

    pcb = tcp_new_ip_type(IPADDR_TYPE_ANY);
    if (pcb == 0) {
        xil_printf("ERROR: tcp_new failed\r\n");
        return -2;
    }

    err = tcp_bind(pcb, IP_ANY_TYPE, QWEN_RUNTIME_PORT);
    if (err != ERR_OK) {
        xil_printf("ERROR: unable to bind port %lu: %d\r\n", (unsigned long)QWEN_RUNTIME_PORT, err);
        return -3;
    }

    pcb = tcp_listen(pcb);
    if (pcb == 0) {
        xil_printf("ERROR: tcp_listen failed\r\n");
        return -4;
    }

    tcp_accept(pcb, accept_callback);
    xil_printf("Qwen2.5 FPGA runtime TCP server started @ port %lu\r\n", (unsigned long)QWEN_RUNTIME_PORT);
    return 0;
}
