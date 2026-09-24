#include "fpga_runtime.h"

#include <string.h>

#include "fpga_platform_config.h"
#include "ip_registry.h"

#ifdef XILINX_STANDALONE
#include "lwip/err.h"
#include "lwip/tcp.h"
#include "xil_printf.h"
#include "xtime_l.h"
#endif

#ifndef FPGA_TCP_MAX_RMS_ROWS
#define FPGA_TCP_MAX_RMS_ROWS 36U
#endif

#define FPGA_TCP_RMS_HEADER_BYTES 20U
#define FPGA_TCP_MAX_RMS_INPUT_BYTES (FPGA_TCP_MAX_RMS_ROWS * FPGA_HIDDEN_SIZE * FPGA_BF16_BYTES)
#define FPGA_TCP_MAX_RMS_WEIGHT_BYTES FPGA_WEIGHT_RMS_BYTES
#define FPGA_TCP_KV_GQA_HEADER_BYTES 24U
#define FPGA_TCP_KV_GQA_KV_HEADS 2U
#define FPGA_TCP_KV_GQA_Q_HEADS 14U
#define FPGA_TCP_KV_GQA_HEAD_DIM 64U
#define FPGA_TCP_KV_GQA_MAX_UPDATE_TOKENS 64U
#define FPGA_TCP_MAX_KV_GQA_INPUT_BYTES \
    (FPGA_TCP_KV_GQA_KV_HEADS * FPGA_TCP_KV_GQA_MAX_UPDATE_TOKENS * FPGA_TCP_KV_GQA_HEAD_DIM * FPGA_BF16_BYTES)
#define FPGA_TCP_MAX_KV_GQA_PAYLOAD_BYTES \
    (FPGA_TCP_KV_GQA_HEADER_BYTES + 2U * FPGA_TCP_MAX_KV_GQA_INPUT_BYTES)
#define FPGA_TCP_MAX_KV_GQA_DEBUG_BYTES \
    (2U * FPGA_TCP_KV_GQA_Q_HEADS * FPGA_TCP_KV_GQA_MAX_UPDATE_TOKENS * FPGA_TCP_KV_GQA_HEAD_DIM * FPGA_BF16_BYTES)
#define FPGA_TCP_MAX_KV_GQA_RESPONSE_BYTES (8U + FPGA_TCP_MAX_KV_GQA_DEBUG_BYTES)
#define FPGA_TCP_LM_HEAD_HEADER_BYTES 48U
#define FPGA_TCP_LM_HEAD_RESPONSE_HEADER_BYTES 32U
#define FPGA_TCP_LM_HEAD_HIDDEN_SIZE 896U
#define FPGA_TCP_LM_HEAD_VOCAB_SIZE 151936U
#define FPGA_TCP_LM_HEAD_HISTORY_WORDS 4748U
#define FPGA_TCP_LM_HEAD_HIDDEN_BYTES (FPGA_TCP_LM_HEAD_HIDDEN_SIZE * 2U)
#define FPGA_TCP_LM_HEAD_HISTORY_BYTES (FPGA_TCP_LM_HEAD_HISTORY_WORDS * 4U)
#define FPGA_TCP_LM_HEAD_LOGITS_BYTES (FPGA_TCP_LM_HEAD_VOCAB_SIZE * 2U)
#define FPGA_TCP_LM_HEAD_MAX_WEIGHT_CHUNK_BYTES (4U * 1024U * 1024U)
#define FPGA_TCP_MAX_LM_HEAD_RUN_PAYLOAD_BYTES \
    (FPGA_TCP_LM_HEAD_HEADER_BYTES + FPGA_TCP_LM_HEAD_HIDDEN_BYTES + FPGA_TCP_LM_HEAD_HISTORY_BYTES)
#define FPGA_TCP_MAX_LM_HEAD_WEIGHT_PAYLOAD_BYTES \
    (FPGA_TCP_LM_HEAD_HEADER_BYTES + FPGA_TCP_LM_HEAD_MAX_WEIGHT_CHUNK_BYTES)
#define FPGA_TCP_MAX_LM_HEAD_PAYLOAD_BYTES \
    ((FPGA_TCP_MAX_LM_HEAD_WEIGHT_PAYLOAD_BYTES > FPGA_TCP_MAX_LM_HEAD_RUN_PAYLOAD_BYTES) ? \
         FPGA_TCP_MAX_LM_HEAD_WEIGHT_PAYLOAD_BYTES : \
         FPGA_TCP_MAX_LM_HEAD_RUN_PAYLOAD_BYTES)
#define FPGA_TCP_MAX_LM_HEAD_RESPONSE_BYTES \
    (FPGA_TCP_LM_HEAD_RESPONSE_HEADER_BYTES + FPGA_TCP_LM_HEAD_LOGITS_BYTES)
#define FPGA_TCP_EMBEDDING_HEADER_BYTES 44U
#define FPGA_TCP_EMBEDDING_RESPONSE_HEADER_BYTES 28U
#define FPGA_TCP_EMBEDDING_HIDDEN_SIZE 896U
#define FPGA_TCP_EMBEDDING_VOCAB_SIZE 151936U
#define FPGA_TCP_EMBEDDING_ROWS 36U
#define FPGA_TCP_EMBEDDING_OUTPUT_BYTES \
    (FPGA_TCP_EMBEDDING_ROWS * FPGA_TCP_EMBEDDING_HIDDEN_SIZE * 2U)
#define FPGA_TCP_MAX_EMBEDDING_WEIGHT_PAYLOAD_BYTES \
    (FPGA_TCP_EMBEDDING_HEADER_BYTES + FPGA_TCP_LM_HEAD_MAX_WEIGHT_CHUNK_BYTES)
#define FPGA_TCP_MAX_EMBEDDING_RUN_PAYLOAD_BYTES \
    (FPGA_TCP_EMBEDDING_HEADER_BYTES + FPGA_TCP_EMBEDDING_ROWS * 4U)
#define FPGA_TCP_MAX_EMBEDDING_PAYLOAD_BYTES \
    ((FPGA_TCP_MAX_EMBEDDING_WEIGHT_PAYLOAD_BYTES > FPGA_TCP_MAX_EMBEDDING_RUN_PAYLOAD_BYTES) ? \
         FPGA_TCP_MAX_EMBEDDING_WEIGHT_PAYLOAD_BYTES : \
         FPGA_TCP_MAX_EMBEDDING_RUN_PAYLOAD_BYTES)
#define FPGA_TCP_MAX_EMBEDDING_RESPONSE_BYTES \
    (FPGA_TCP_EMBEDDING_RESPONSE_HEADER_BYTES + FPGA_TCP_EMBEDDING_OUTPUT_BYTES)
#define FPGA_TCP_PROJECTION_BYTES FPGA_BF16_BYTES
#define FPGA_TCP_SWIGLU_FP16_BYTES 2U
#define FPGA_TCP_SWIGLU_FP32_BYTES 4U
#define FPGA_TCP_QKV_HEADER_BYTES 48U
#define FPGA_TCP_QKV_Q_BYTES (FPGA_TCP_MAX_RMS_ROWS * FPGA_TCP_LM_HEAD_HIDDEN_SIZE * FPGA_TCP_PROJECTION_BYTES)
#define FPGA_TCP_QKV_KV_BYTES (FPGA_TCP_MAX_RMS_ROWS * 2U * 64U * FPGA_TCP_PROJECTION_BYTES)
#define FPGA_TCP_QKV_WQ_BYTES (FPGA_TCP_LM_HEAD_HIDDEN_SIZE * FPGA_TCP_LM_HEAD_HIDDEN_SIZE * FPGA_TCP_PROJECTION_BYTES)
#define FPGA_TCP_QKV_WKV_BYTES (2U * 64U * FPGA_TCP_LM_HEAD_HIDDEN_SIZE * FPGA_TCP_PROJECTION_BYTES)
#define FPGA_TCP_QKV_BQ_BYTES (FPGA_TCP_LM_HEAD_HIDDEN_SIZE * FPGA_TCP_PROJECTION_BYTES)
#define FPGA_TCP_QKV_BKV_BYTES (2U * 64U * FPGA_TCP_PROJECTION_BYTES)
#define FPGA_TCP_MAX_QKV_PAYLOAD_BYTES \
    (FPGA_TCP_QKV_HEADER_BYTES + FPGA_TCP_QKV_Q_BYTES + FPGA_TCP_QKV_WQ_BYTES + \
     2U * FPGA_TCP_QKV_WKV_BYTES + FPGA_TCP_QKV_BQ_BYTES + 2U * FPGA_TCP_QKV_BKV_BYTES)
#define FPGA_TCP_MAX_QKV_RESPONSE_BYTES \
    (12U + FPGA_TCP_QKV_Q_BYTES + 2U * FPGA_TCP_QKV_KV_BYTES)
#define FPGA_TCP_ATTENTION_OUT_HEADER_BYTES 16U
#define FPGA_TCP_ATTENTION_OUT_WEIGHT_BYTES FPGA_TCP_QKV_WQ_BYTES
#define FPGA_TCP_MAX_ATTENTION_OUT_PAYLOAD_BYTES \
    (FPGA_TCP_ATTENTION_OUT_HEADER_BYTES + FPGA_TCP_QKV_Q_BYTES + FPGA_TCP_ATTENTION_OUT_WEIGHT_BYTES)
#define FPGA_TCP_MAX_ATTENTION_OUT_RESPONSE_BYTES FPGA_TCP_QKV_Q_BYTES
#define FPGA_TCP_ADD_HEADER_BYTES 16U
#define FPGA_TCP_MAX_ADD_PAYLOAD_BYTES (FPGA_TCP_ADD_HEADER_BYTES + 2U * FPGA_TCP_QKV_Q_BYTES)
#define FPGA_TCP_MAX_ADD_RESPONSE_BYTES FPGA_TCP_QKV_Q_BYTES
#define FPGA_TCP_SWIGLU_MLP_HEADER_BYTES 36U
#define FPGA_TCP_SWIGLU_MLP_ROWS 36U
#define FPGA_TCP_SWIGLU_MLP_HIDDEN_SIZE 896U
#define FPGA_TCP_SWIGLU_MLP_INTERMEDIATE_SIZE 4864U
#define FPGA_TCP_SWIGLU_MLP_INPUT_BYTES \
    (FPGA_TCP_SWIGLU_MLP_ROWS * FPGA_TCP_SWIGLU_MLP_HIDDEN_SIZE * FPGA_TCP_SWIGLU_FP16_BYTES)
#define FPGA_TCP_SWIGLU_MLP_GATE_WEIGHT_BYTES \
    (FPGA_TCP_SWIGLU_MLP_INTERMEDIATE_SIZE * FPGA_TCP_SWIGLU_MLP_HIDDEN_SIZE * FPGA_TCP_SWIGLU_FP16_BYTES)
#define FPGA_TCP_SWIGLU_MLP_UP_WEIGHT_BYTES FPGA_TCP_SWIGLU_MLP_GATE_WEIGHT_BYTES
#define FPGA_TCP_SWIGLU_MLP_DOWN_WEIGHT_BYTES \
    (FPGA_TCP_SWIGLU_MLP_HIDDEN_SIZE * FPGA_TCP_SWIGLU_MLP_INTERMEDIATE_SIZE * FPGA_TCP_SWIGLU_FP16_BYTES)
#define FPGA_TCP_MAX_SWIGLU_MLP_PAYLOAD_BYTES \
    (FPGA_TCP_SWIGLU_MLP_HEADER_BYTES + \
     FPGA_TCP_SWIGLU_MLP_INPUT_BYTES + \
     FPGA_TCP_SWIGLU_MLP_GATE_WEIGHT_BYTES + \
     FPGA_TCP_SWIGLU_MLP_UP_WEIGHT_BYTES + \
     FPGA_TCP_SWIGLU_MLP_DOWN_WEIGHT_BYTES)
#define FPGA_TCP_MAX_SWIGLU_MLP_RESPONSE_BYTES \
    (8U + FPGA_TCP_SWIGLU_MLP_ROWS * FPGA_TCP_SWIGLU_MLP_HIDDEN_SIZE * FPGA_TCP_SWIGLU_FP32_BYTES)
#define FPGA_TCP_MAX_RMS_PAYLOAD_BYTES \
    (FPGA_TCP_RMS_HEADER_BYTES + FPGA_TCP_MAX_RMS_INPUT_BYTES + FPGA_TCP_MAX_RMS_WEIGHT_BYTES)
#define FPGA_TCP_MAX_RMS_KV_PAYLOAD_BYTES \
    ((FPGA_TCP_MAX_RMS_PAYLOAD_BYTES > FPGA_TCP_MAX_KV_GQA_PAYLOAD_BYTES) ? \
         FPGA_TCP_MAX_RMS_PAYLOAD_BYTES : \
         FPGA_TCP_MAX_KV_GQA_PAYLOAD_BYTES)
#define FPGA_TCP_MAX_RMS_KV_LM_PAYLOAD_BYTES \
    ((FPGA_TCP_MAX_RMS_KV_PAYLOAD_BYTES > FPGA_TCP_MAX_LM_HEAD_PAYLOAD_BYTES) ? \
         FPGA_TCP_MAX_RMS_KV_PAYLOAD_BYTES : \
         FPGA_TCP_MAX_LM_HEAD_PAYLOAD_BYTES)
#define FPGA_TCP_MAX_RMS_KV_LM_EMBEDDING_PAYLOAD_BYTES \
    ((FPGA_TCP_MAX_RMS_KV_LM_PAYLOAD_BYTES > FPGA_TCP_MAX_EMBEDDING_PAYLOAD_BYTES) ? \
         FPGA_TCP_MAX_RMS_KV_LM_PAYLOAD_BYTES : \
         FPGA_TCP_MAX_EMBEDDING_PAYLOAD_BYTES)
#define FPGA_TCP_MAX_QKV_ATTENTION_PAYLOAD_BYTES \
    ((FPGA_TCP_MAX_QKV_PAYLOAD_BYTES > FPGA_TCP_MAX_ATTENTION_OUT_PAYLOAD_BYTES) ? \
         FPGA_TCP_MAX_QKV_PAYLOAD_BYTES : \
         FPGA_TCP_MAX_ATTENTION_OUT_PAYLOAD_BYTES)
#define FPGA_TCP_MAX_LINEAR_PAYLOAD_BYTES \
    ((FPGA_TCP_MAX_QKV_ATTENTION_PAYLOAD_BYTES > FPGA_TCP_MAX_ADD_PAYLOAD_BYTES) ? \
         FPGA_TCP_MAX_QKV_ATTENTION_PAYLOAD_BYTES : \
         FPGA_TCP_MAX_ADD_PAYLOAD_BYTES)
#define FPGA_TCP_MAX_MODULE_PAYLOAD_BYTES \
    ((FPGA_TCP_MAX_LINEAR_PAYLOAD_BYTES > FPGA_TCP_MAX_SWIGLU_MLP_PAYLOAD_BYTES) ? \
         FPGA_TCP_MAX_LINEAR_PAYLOAD_BYTES : \
         FPGA_TCP_MAX_SWIGLU_MLP_PAYLOAD_BYTES)
#define FPGA_TCP_MAX_PAYLOAD_BYTES \
    ((FPGA_TCP_MAX_RMS_KV_LM_EMBEDDING_PAYLOAD_BYTES > FPGA_TCP_MAX_MODULE_PAYLOAD_BYTES) ? \
         FPGA_TCP_MAX_RMS_KV_LM_EMBEDDING_PAYLOAD_BYTES : \
         FPGA_TCP_MAX_MODULE_PAYLOAD_BYTES)
#define FPGA_TCP_MAX_RMS_KV_RESPONSE_PAYLOAD_BYTES \
    ((FPGA_TCP_MAX_RMS_INPUT_BYTES > FPGA_TCP_MAX_KV_GQA_RESPONSE_BYTES) ? \
         FPGA_TCP_MAX_RMS_INPUT_BYTES : \
         FPGA_TCP_MAX_KV_GQA_RESPONSE_BYTES)
#define FPGA_TCP_MAX_QKV_LINEAR_RESPONSE_BYTES \
    ((FPGA_TCP_MAX_QKV_RESPONSE_BYTES > FPGA_TCP_MAX_ATTENTION_OUT_RESPONSE_BYTES) ? \
         FPGA_TCP_MAX_QKV_RESPONSE_BYTES : \
         FPGA_TCP_MAX_ATTENTION_OUT_RESPONSE_BYTES)
#define FPGA_TCP_MAX_ADD_LINEAR_RESPONSE_BYTES \
    ((FPGA_TCP_MAX_QKV_LINEAR_RESPONSE_BYTES > FPGA_TCP_MAX_ADD_RESPONSE_BYTES) ? \
         FPGA_TCP_MAX_QKV_LINEAR_RESPONSE_BYTES : \
         FPGA_TCP_MAX_ADD_RESPONSE_BYTES)
#define FPGA_TCP_MAX_MODULE_RESPONSE_BYTES \
    ((FPGA_TCP_MAX_ADD_LINEAR_RESPONSE_BYTES > FPGA_TCP_MAX_SWIGLU_MLP_RESPONSE_BYTES) ? \
         FPGA_TCP_MAX_ADD_LINEAR_RESPONSE_BYTES : \
         FPGA_TCP_MAX_SWIGLU_MLP_RESPONSE_BYTES)
#define FPGA_TCP_MAX_RESPONSE_PAYLOAD_BYTES \
    ((FPGA_TCP_MAX_RMS_KV_RESPONSE_PAYLOAD_BYTES > FPGA_TCP_MAX_LM_HEAD_RESPONSE_BYTES) ? \
         ((FPGA_TCP_MAX_RMS_KV_RESPONSE_PAYLOAD_BYTES > FPGA_TCP_MAX_MODULE_RESPONSE_BYTES) ? \
              ((FPGA_TCP_MAX_RMS_KV_RESPONSE_PAYLOAD_BYTES > FPGA_TCP_MAX_EMBEDDING_RESPONSE_BYTES) ? \
                   FPGA_TCP_MAX_RMS_KV_RESPONSE_PAYLOAD_BYTES : \
                   FPGA_TCP_MAX_EMBEDDING_RESPONSE_BYTES) : \
              ((FPGA_TCP_MAX_MODULE_RESPONSE_BYTES > FPGA_TCP_MAX_EMBEDDING_RESPONSE_BYTES) ? \
                   FPGA_TCP_MAX_MODULE_RESPONSE_BYTES : \
                   FPGA_TCP_MAX_EMBEDDING_RESPONSE_BYTES)) : \
         ((FPGA_TCP_MAX_LM_HEAD_RESPONSE_BYTES > FPGA_TCP_MAX_MODULE_RESPONSE_BYTES) ? \
              ((FPGA_TCP_MAX_LM_HEAD_RESPONSE_BYTES > FPGA_TCP_MAX_EMBEDDING_RESPONSE_BYTES) ? \
                   FPGA_TCP_MAX_LM_HEAD_RESPONSE_BYTES : \
                   FPGA_TCP_MAX_EMBEDDING_RESPONSE_BYTES) : \
              ((FPGA_TCP_MAX_MODULE_RESPONSE_BYTES > FPGA_TCP_MAX_EMBEDDING_RESPONSE_BYTES) ? \
                   FPGA_TCP_MAX_MODULE_RESPONSE_BYTES : \
                   FPGA_TCP_MAX_EMBEDDING_RESPONSE_BYTES)))
#define FPGA_TCP_MAX_REQUEST_BYTES (sizeof(fpga_request_header_t) + FPGA_TCP_MAX_PAYLOAD_BYTES)
#define FPGA_TCP_MAX_RESPONSE_BYTES (sizeof(fpga_response_header_t) + FPGA_TCP_MAX_RESPONSE_PAYLOAD_BYTES)

#ifdef XILINX_STANDALONE
typedef struct {
    uint8_t rx_buffer[FPGA_TCP_MAX_REQUEST_BYTES] __attribute__((aligned(FPGA_BUFFER_ALIGNMENT)));
    uint8_t tx_buffer[FPGA_TCP_MAX_RESPONSE_BYTES] __attribute__((aligned(FPGA_BUFFER_ALIGNMENT)));
    uint32_t rx_len;
    uint32_t expected_len;
    uint32_t tx_len;
    uint32_t tx_offset;
    uint32_t tx_acked;
    uint32_t tx_last_reported_acked;
    uint32_t tx_done_reported;
    uint32_t active_opcode;
    fpga_runtime_t *runtime;
    struct tcp_pcb *pcb;
    uint32_t in_use;
    uint32_t async_pending;
    uint64_t async_request_id;
    XTime async_start;
} fpga_tcp_session_t;

static fpga_tcp_session_t g_session;
static fpga_runtime_t g_vitis_runtime;

#define FPGA_TCP_OPCODE_STATS_LIMIT 128U

typedef struct {
    uint64_t calls;
    uint64_t hw_time_us_sum;
    uint64_t total_time_us_sum;
} fpga_opcode_timing_t;

static fpga_opcode_timing_t g_opcode_timing[FPGA_TCP_OPCODE_STATS_LIMIT];

static uint32_t ticks_to_us32(XTime ticks)
{
    const uint64_t us = ((uint64_t)ticks * 1000000ULL) / (uint64_t)COUNTS_PER_SECOND;
    return us > 0xFFFFFFFFULL ? 0xFFFFFFFFU : (uint32_t)us;
}

static uint32_t u64_to_u32_saturating(uint64_t value)
{
    return value > 0xFFFFFFFFULL ? 0xFFFFFFFFU : (uint32_t)value;
}

static void update_opcode_timing_average(
    uint32_t opcode,
    uint32_t hw_time_us,
    uint32_t total_time_us,
    uint32_t *avg_hw_time_us,
    uint32_t *avg_total_time_us)
{
    fpga_opcode_timing_t *timing;

    if (avg_hw_time_us == 0 || avg_total_time_us == 0) {
        return;
    }

    *avg_hw_time_us = hw_time_us;
    *avg_total_time_us = total_time_us;
    if (opcode >= FPGA_TCP_OPCODE_STATS_LIMIT || opcode == (uint32_t)FPGA_OP_PING) {
        return;
    }

    timing = &g_opcode_timing[opcode];
    timing->calls++;
    timing->hw_time_us_sum += hw_time_us;
    timing->total_time_us_sum += total_time_us;

    *avg_hw_time_us = u64_to_u32_saturating(timing->hw_time_us_sum / timing->calls);
    *avg_total_time_us = u64_to_u32_saturating(timing->total_time_us_sum / timing->calls);
}

static int magic_matches(const uint8_t magic[8], const char expected[8])
{
    return memcmp(magic, expected, 8) == 0;
}

static const char *status_message(fpga_status_t status)
{
    switch (status) {
    case FPGA_STATUS_OK:
        return "";
    case FPGA_STATUS_BAD_REQUEST:
        return "bad request";
    case FPGA_STATUS_UNSUPPORTED:
        return "unsupported opcode or driver";
    case FPGA_STATUS_TIMEOUT:
        return "IP timeout";
    case FPGA_STATUS_IP_NOT_READY:
        return "IP is not ready";
    case FPGA_STATUS_BUSY:
        return "scheduler is busy";
    case FPGA_STATUS_MODEL_NOT_READY:
        return "SD model is not preloaded";
    case FPGA_STATUS_SEQUENCE_LIMIT:
        return "sequence limit exceeded";
    case FPGA_STATUS_STATE_MISMATCH:
        return "scheduler state mismatch";
    case FPGA_STATUS_ERROR:
    default:
        return "runtime error";
    }
}

static err_t send_pending(struct tcp_pcb *tpcb, fpga_tcp_session_t *session)
{
    uint32_t start_offset = session->tx_offset;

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
    if (session->tx_len > 65536U && start_offset != session->tx_offset) {
        xil_printf(
            "[TCP] queued opcode=%lu offset=%lu/%lu sndbuf=%lu\r\n",
            (unsigned long)session->active_opcode,
            (unsigned long)session->tx_offset,
            (unsigned long)session->tx_len,
            (unsigned long)tcp_sndbuf(tpcb));
    }
    return ERR_OK;
}

static void prepare_response(
    fpga_tcp_session_t *session,
    uint64_t request_id,
    fpga_status_t status,
    const uint8_t *payload,
    uint32_t payload_len,
    uint32_t hw_time_us,
    uint32_t total_time_us)
{
    fpga_response_header_t header;

    memcpy(header.magic, FPGA_PROTOCOL_RESPONSE_MAGIC, 8);
    header.request_id = request_id;
    header.status = (uint32_t)status;
    header.payload_bytes = payload_len;
    header.hw_time_us = hw_time_us;
    header.total_time_us = total_time_us;

    memcpy(session->tx_buffer, &header, sizeof(header));
    if (payload_len > 0U && payload != 0 && payload != &session->tx_buffer[sizeof(header)]) {
        memcpy(&session->tx_buffer[sizeof(header)], payload, payload_len);
    }
    session->tx_len = sizeof(header) + payload_len;
    session->tx_offset = 0U;
    session->tx_acked = 0U;
    session->tx_last_reported_acked = 0U;
    session->tx_done_reported = 0U;
}

static err_t prepare_error_and_send(
    struct tcp_pcb *tpcb,
    fpga_tcp_session_t *session,
    uint64_t request_id,
    fpga_status_t status,
    const char *message,
    uint32_t hw_time_us,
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
        hw_time_us,
        ticks_to_us32(total_end - total_start));
    return send_pending(tpcb, session);
}

static err_t process_request(struct tcp_pcb *tpcb, fpga_tcp_session_t *session)
{
    fpga_request_header_t request;
    uint8_t *response_payload = &session->tx_buffer[sizeof(fpga_response_header_t)];
    uint32_t response_payload_bytes = 0U;
    fpga_status_t status;
    XTime total_start;
    XTime total_end;
    const uint8_t *payload;
    uint32_t hw_time_us = 0U;
    uint32_t total_time_us = 0U;
    uint32_t avg_hw_time_us = 0U;
    uint32_t avg_total_time_us = 0U;

    XTime_GetTime(&total_start);
    memcpy(&request, session->rx_buffer, sizeof(request));

    if (!magic_matches(request.magic, FPGA_PROTOCOL_REQUEST_MAGIC)) {
        return prepare_error_and_send(
            tpcb, session, request.request_id, FPGA_STATUS_BAD_REQUEST, "bad request magic", 0U, total_start);
    }
    if (request.payload_bytes > FPGA_TCP_MAX_PAYLOAD_BYTES) {
        return prepare_error_and_send(
            tpcb, session, request.request_id, FPGA_STATUS_BAD_REQUEST, "payload too large", 0U, total_start);
    }
    if (session->rx_len < sizeof(request) + request.payload_bytes) {
        return prepare_error_and_send(
            tpcb, session, request.request_id, FPGA_STATUS_BAD_REQUEST, "incomplete request", 0U, total_start);
    }

    payload = &session->rx_buffer[sizeof(request)];
    session->active_opcode = request.opcode;
    if (request.opcode == FPGA_OP_RUN_GENERATE) {
        status = fpga_scheduler_submit_generate(
            session->runtime,
            request.request_id,
            payload,
            request.payload_bytes);
        if (status != FPGA_STATUS_OK) {
            return prepare_error_and_send(
                tpcb,
                session,
                request.request_id,
                status,
                status_message(status),
                0U,
                total_start);
        }
        session->async_pending = 1U;
        session->async_request_id = request.request_id;
        session->async_start = total_start;
        session->rx_len = 0U;
        session->expected_len = 0U;
        xil_printf(
            "[TCP] accepted RUN_GENERATE request=%llu prompt=%lu max_new=%lu\r\n",
            (unsigned long long)request.request_id,
            (unsigned long)((const fpga_generate_request_payload_t *)payload)->prompt_len,
            (unsigned long)((const fpga_generate_request_payload_t *)payload)->max_new_tokens);
        return ERR_OK;
    }
    status = fpga_runtime_dispatch(
        session->runtime,
        &request,
        payload,
        response_payload,
        FPGA_TCP_MAX_RESPONSE_PAYLOAD_BYTES,
        &response_payload_bytes,
        &hw_time_us);

    XTime_GetTime(&total_end);
    total_time_us = ticks_to_us32(total_end - total_start);
    if (status == FPGA_STATUS_OK) {
        update_opcode_timing_average(
            request.opcode,
            hw_time_us,
            total_time_us,
            &avg_hw_time_us,
            &avg_total_time_us);
    }

    xil_printf(
        "[TCP] dispatch opcode=%lu status=%lu request_payload=%lu response_payload=%lu hw_us=%lu total_us=%lu avg_hw_us=%lu avg_total_us=%lu\r\n",
        (unsigned long)request.opcode,
        (unsigned long)status,
        (unsigned long)request.payload_bytes,
        (unsigned long)response_payload_bytes,
        (unsigned long)hw_time_us,
        (unsigned long)total_time_us,
        (unsigned long)avg_hw_time_us,
        (unsigned long)avg_total_time_us);
    if (status != FPGA_STATUS_OK) {
        const char *message = status_message(status);
        if (response_payload_bytes > 0U) {
            prepare_response(
                session,
                request.request_id,
                status,
                response_payload,
                response_payload_bytes,
                hw_time_us,
                total_time_us);
            return send_pending(tpcb, session);
        }
        return prepare_error_and_send(tpcb, session, request.request_id, status, message, hw_time_us, total_start);
    }

    prepare_response(
        session,
        request.request_id,
        status,
        response_payload,
        response_payload_bytes,
        avg_hw_time_us,
        avg_total_time_us);
    return send_pending(tpcb, session);
}

static void update_expected_len(fpga_tcp_session_t *session)
{
    fpga_request_header_t request;
    uint32_t expected;

    if (session->expected_len != 0U || session->rx_len < sizeof(request)) {
        return;
    }

    memcpy(&request, session->rx_buffer, sizeof(request));
    expected = sizeof(request) + request.payload_bytes;
    if (request.payload_bytes > FPGA_TCP_MAX_PAYLOAD_BYTES || expected > FPGA_TCP_MAX_REQUEST_BYTES) {
        session->expected_len = sizeof(request);
        return;
    }
    session->expected_len = expected;
}

static err_t sent_callback(void *arg, struct tcp_pcb *tpcb, u16_t len)
{
    fpga_tcp_session_t *session = (fpga_tcp_session_t *)arg;
    session->tx_acked += (uint32_t)len;
    if (session->tx_len > 65536U &&
        (session->tx_acked == session->tx_len ||
         session->tx_acked - session->tx_last_reported_acked >= 32768U)) {
        xil_printf(
            "[TCP] acked opcode=%lu bytes=%lu/%lu\r\n",
            (unsigned long)session->active_opcode,
            (unsigned long)session->tx_acked,
            (unsigned long)session->tx_len);
        session->tx_last_reported_acked = session->tx_acked;
    }
    if (session->tx_len != 0U &&
        session->tx_acked >= session->tx_len &&
        session->tx_done_reported == 0U) {
        xil_printf(
            "[TCP] response sent opcode=%lu bytes=%lu\r\n",
            (unsigned long)session->active_opcode,
            (unsigned long)session->tx_len);
        session->tx_done_reported = 1U;
    }
    return send_pending(tpcb, session);
}

static err_t recv_callback(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err)
{
    fpga_tcp_session_t *session = (fpga_tcp_session_t *)arg;
    struct pbuf *q;

    if (p == 0) {
        if (session->async_pending != 0U) {
            fpga_scheduler_abort(&session->runtime->scheduler);
            session->async_pending = 0U;
        }
        if (session->tx_len != 0U && session->tx_acked < session->tx_len) {
            xil_printf(
                "[TCP] peer closed before full ack opcode=%lu queued=%lu/%lu acked=%lu/%lu\r\n",
                (unsigned long)session->active_opcode,
                (unsigned long)session->tx_offset,
                (unsigned long)session->tx_len,
                (unsigned long)session->tx_acked,
                (unsigned long)session->tx_len);
        }
        tcp_recv(tpcb, 0);
        tcp_sent(tpcb, 0);
        session->in_use = 0U;
        session->pcb = 0;
        tcp_close(tpcb);
        return ERR_OK;
    }
    if (err != ERR_OK) {
        pbuf_free(p);
        return err;
    }

    tcp_recved(tpcb, p->tot_len);
    for (q = p; q != 0; q = q->next) {
        if (session->rx_len + q->len > FPGA_TCP_MAX_REQUEST_BYTES) {
            XTime total_start;
            XTime_GetTime(&total_start);
            pbuf_free(p);
            return prepare_error_and_send(
                tpcb, session, 0ULL, FPGA_STATUS_BAD_REQUEST, "request too large", 0U, total_start);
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

static uint32_t session_is_stale_after_response(const fpga_tcp_session_t *session)
{
    return session != 0 &&
        session->in_use != 0U &&
        session->async_pending == 0U &&
        session->tx_len != 0U &&
        session->tx_offset >= session->tx_len;
}

static void close_stale_session(fpga_tcp_session_t *session)
{
    struct tcp_pcb *oldpcb;

    if (session == 0 || session->pcb == 0) {
        return;
    }

    oldpcb = session->pcb;
    tcp_recv(oldpcb, 0);
    tcp_sent(oldpcb, 0);
    tcp_arg(oldpcb, 0);
    if (tcp_close(oldpcb) != ERR_OK) {
        tcp_abort(oldpcb);
    }
    memset(session, 0, sizeof(*session));
}

static err_t accept_callback(void *arg, struct tcp_pcb *newpcb, err_t err)
{
    fpga_runtime_t *runtime = (fpga_runtime_t *)arg;

    if (err != ERR_OK || newpcb == 0 || runtime == 0) {
        return ERR_VAL;
    }

    if (g_session.in_use != 0U) {
        if (session_is_stale_after_response(&g_session) != 0U) {
            xil_printf("WARNING: closing stale TCP session before accepting a new client\r\n");
            close_stale_session(&g_session);
        } else {
            xil_printf("WARNING: rejecting concurrent TCP client while request is active\r\n");
            tcp_abort(newpcb);
            return ERR_ABRT;
        }
    }

    memset(&g_session, 0, sizeof(g_session));
    g_session.runtime = runtime;
    g_session.pcb = newpcb;
    g_session.in_use = 1U;
    tcp_arg(newpcb, &g_session);
    tcp_recv(newpcb, recv_callback);
    tcp_sent(newpcb, sent_callback);

    return ERR_OK;
}

fpga_status_t fpga_tcp_server_start(fpga_runtime_t *runtime)
{
    struct tcp_pcb *pcb;
    err_t err;

    if (runtime == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    pcb = tcp_new_ip_type(IPADDR_TYPE_ANY);
    if (pcb == 0) {
        xil_printf("ERROR: tcp_new failed\r\n");
        return FPGA_STATUS_ERROR;
    }

    err = tcp_bind(pcb, IP_ANY_TYPE, FPGA_PROTOCOL_PORT);
    if (err != ERR_OK) {
        xil_printf("ERROR: unable to bind port %lu: %d\r\n", (unsigned long)FPGA_PROTOCOL_PORT, err);
        return FPGA_STATUS_ERROR;
    }

    pcb = tcp_listen(pcb);
    if (pcb == 0) {
        xil_printf("ERROR: tcp_listen failed\r\n");
        return FPGA_STATUS_ERROR;
    }

    tcp_arg(pcb, runtime);
    tcp_accept(pcb, accept_callback);
    xil_printf("Qwen2.5 FPGA runtime TCP server started @ port %lu\r\n", (unsigned long)FPGA_PROTOCOL_PORT);
    return FPGA_STATUS_OK;
}

int transfer_data(void)
{
    fpga_tcp_session_t *session = &g_session;
    uint8_t *response_payload;
    uint32_t response_payload_bytes = 0U;
    fpga_status_t status;
    fpga_status_t result_status;
    XTime async_end;
    uint32_t total_time_us;
    uint32_t avg_hw_time_us = 0U;
    uint32_t avg_total_time_us = 0U;

    if (session->in_use == 0U || session->async_pending == 0U || session->runtime == 0) {
        return 0;
    }

    status = fpga_scheduler_step(session->runtime);
    if (status != FPGA_STATUS_OK &&
        fpga_scheduler_response_ready(&session->runtime->scheduler) == 0U) {
        xil_printf("ERROR: RUN_GENERATE scheduler step failed status=%lu\r\n", (unsigned long)status);
        fpga_scheduler_abort(&session->runtime->scheduler);
        session->async_pending = 0U;
        return 0;
    }
    if (fpga_scheduler_response_ready(&session->runtime->scheduler) == 0U) {
        return 0;
    }

    result_status = session->runtime->scheduler.result_status;
    response_payload = &session->tx_buffer[sizeof(fpga_response_header_t)];
    status = fpga_scheduler_build_response(
        &session->runtime->scheduler,
        response_payload,
        FPGA_TCP_MAX_RESPONSE_PAYLOAD_BYTES,
        &response_payload_bytes);
    if (status != FPGA_STATUS_OK) {
        response_payload = 0;
        response_payload_bytes = 0U;
        result_status = status;
    }
    XTime_GetTime(&async_end);
    total_time_us = ticks_to_us32(async_end - session->async_start);
    if (result_status == FPGA_STATUS_OK) {
        update_opcode_timing_average(
            FPGA_OP_RUN_GENERATE,
            session->runtime->scheduler.job_total_time_us,
            total_time_us,
            &avg_hw_time_us,
            &avg_total_time_us);
    } else {
        avg_hw_time_us = session->runtime->scheduler.job_total_time_us;
        avg_total_time_us = total_time_us;
    }
    prepare_response(
        session,
        session->async_request_id,
        result_status,
        response_payload,
        response_payload_bytes,
        avg_hw_time_us,
        avg_total_time_us);
    session->async_pending = 0U;
    fpga_scheduler_release(&session->runtime->scheduler);
    return (int)send_pending(session->pcb, session);
}

void print_app_header(void)
{
    xil_printf("\r\n----- Qwen2.5 FPGA runtime TCP server -----\r\n");
    xil_printf("TCP port: %lu\r\n", (unsigned long)FPGA_PROTOCOL_PORT);
    xil_printf("Protocol: OFQWNRQ1/OFQWNRP1\r\n");
    xil_printf("Supported opcodes: PING, RUN_RMSNORM, RUN_KV_CACHE_UPDATE, RUN_LM_HEAD,\r\n");
    xil_printf("                 RUN_EMBEDDING,\r\n");
    xil_printf("                 RUN_QKV_PROJECTION, RUN_ROPE, RUN_QK_SOFTMAX,\r\n");
    xil_printf("                 RUN_ATTENTION_OUT_PROJ, RUN_ADD, RUN_SWIGLU_MLP\r\n");
    xil_printf("                 RUN_GENERATE (PS-owned async scheduler)\r\n");
    xil_printf("SD weight opcodes: SD_WEIGHT_STATUS, SD_WEIGHT_LOAD_SHARED, SD_WEIGHT_PRELOAD_ALL, SD_WEIGHT_PRELOAD_LAYER, SD_WEIGHT_PRELOAD_FINAL, SD_WEIGHT_PRELOAD_ROPE, SD_WEIGHT_CLEAR_CACHE\r\n");
    xil_printf("Default RMSNorm TCP rows<=%lu, hidden=%lu, bf16\r\n",
               (unsigned long)FPGA_TCP_MAX_RMS_ROWS,
               (unsigned long)FPGA_HIDDEN_SIZE);
    xil_printf("Default KV/GQA TCP chunk<=%lu, q_heads=%lu, kv_heads=%lu, head_dim=%lu\r\n",
               (unsigned long)FPGA_TCP_KV_GQA_MAX_UPDATE_TOKENS,
               (unsigned long)FPGA_TCP_KV_GQA_Q_HEADS,
               (unsigned long)FPGA_TCP_KV_GQA_KV_HEADS,
               (unsigned long)FPGA_TCP_KV_GQA_HEAD_DIM);
    xil_printf("Default LM_HEAD TCP weight_chunk<=%lu bytes, hidden=%lu, vocab=%lu, fp16\r\n",
               (unsigned long)FPGA_TCP_LM_HEAD_MAX_WEIGHT_CHUNK_BYTES,
               (unsigned long)FPGA_TCP_LM_HEAD_HIDDEN_SIZE,
               (unsigned long)FPGA_TCP_LM_HEAD_VOCAB_SIZE);
    xil_printf("Default EMBEDDING TCP rows<=%lu, hidden=%lu, vocab=%lu, fp16\r\n",
               (unsigned long)FPGA_TCP_EMBEDDING_ROWS,
               (unsigned long)FPGA_TCP_EMBEDDING_HIDDEN_SIZE,
               (unsigned long)FPGA_TCP_EMBEDDING_VOCAB_SIZE);
    xil_printf("Default Module04/10/11 TCP rows<=%lu, hidden=%lu, bf16 wire\r\n",
               (unsigned long)FPGA_TCP_MAX_RMS_ROWS,
               (unsigned long)FPGA_TCP_LM_HEAD_HIDDEN_SIZE);
    xil_printf("Default SwiGLU MLP TCP rows<=%lu, hidden=%lu, intermediate=%lu, in/weight fp16, out fp32\r\n",
               (unsigned long)FPGA_TCP_SWIGLU_MLP_ROWS,
               (unsigned long)FPGA_TCP_SWIGLU_MLP_HIDDEN_SIZE,
               (unsigned long)FPGA_TCP_SWIGLU_MLP_INTERMEDIATE_SIZE);
}

int start_application(void)
{
    fpga_status_t status = fpga_runtime_init(&g_vitis_runtime);
    if (status != FPGA_STATUS_OK) {
        xil_printf("ERROR: fpga_runtime_init failed: %lu\r\n", (unsigned long)status);
        return -1;
    }
    fpga_ip_print_registry();
    status = fpga_tcp_server_start(&g_vitis_runtime);
    return status == FPGA_STATUS_OK ? 0 : -1;
}
#else
fpga_status_t fpga_tcp_server_start(fpga_runtime_t *runtime)
{
    if (runtime == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    return FPGA_STATUS_UNSUPPORTED;
}
#endif
