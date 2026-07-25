#include "fpga_runtime.h"

#include <string.h>

#include "fpga_platform_config.h"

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
#define FPGA_TCP_MAX_RMS_PAYLOAD_BYTES \
    (FPGA_TCP_RMS_HEADER_BYTES + FPGA_TCP_MAX_RMS_INPUT_BYTES + FPGA_TCP_MAX_RMS_WEIGHT_BYTES)
#define FPGA_TCP_MAX_PAYLOAD_BYTES \
    ((FPGA_TCP_MAX_RMS_PAYLOAD_BYTES > FPGA_TCP_MAX_KV_GQA_PAYLOAD_BYTES) ? \
         FPGA_TCP_MAX_RMS_PAYLOAD_BYTES : \
         FPGA_TCP_MAX_KV_GQA_PAYLOAD_BYTES)
#define FPGA_TCP_MAX_RESPONSE_PAYLOAD_BYTES \
    ((FPGA_TCP_MAX_RMS_INPUT_BYTES > FPGA_TCP_MAX_KV_GQA_RESPONSE_BYTES) ? \
         FPGA_TCP_MAX_RMS_INPUT_BYTES : \
         FPGA_TCP_MAX_KV_GQA_RESPONSE_BYTES)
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
    fpga_runtime_t *runtime;
} fpga_tcp_session_t;

static fpga_tcp_session_t g_session;
static fpga_runtime_t g_vitis_runtime;

static uint32_t ticks_to_us32(XTime ticks)
{
    const uint64_t us = ((uint64_t)ticks * 1000000ULL) / (uint64_t)COUNTS_PER_SECOND;
    return us > 0xFFFFFFFFULL ? 0xFFFFFFFFU : (uint32_t)us;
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
    case FPGA_STATUS_ERROR:
    default:
        return "runtime error";
    }
}

static err_t send_pending(struct tcp_pcb *tpcb, fpga_tcp_session_t *session)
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
}

static err_t prepare_error_and_send(
    struct tcp_pcb *tpcb,
    fpga_tcp_session_t *session,
    uint64_t request_id,
    fpga_status_t status,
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

static err_t process_request(struct tcp_pcb *tpcb, fpga_tcp_session_t *session)
{
    fpga_request_header_t request;
    uint8_t *response_payload = &session->tx_buffer[sizeof(fpga_response_header_t)];
    uint32_t response_payload_bytes = 0U;
    fpga_status_t status;
    XTime total_start;
    XTime total_end;
    const uint8_t *payload;

    XTime_GetTime(&total_start);
    memcpy(&request, session->rx_buffer, sizeof(request));

    if (!magic_matches(request.magic, FPGA_PROTOCOL_REQUEST_MAGIC)) {
        return prepare_error_and_send(
            tpcb, session, request.request_id, FPGA_STATUS_BAD_REQUEST, "bad request magic", total_start);
    }
    if (request.payload_bytes > FPGA_TCP_MAX_PAYLOAD_BYTES) {
        return prepare_error_and_send(
            tpcb, session, request.request_id, FPGA_STATUS_BAD_REQUEST, "payload too large", total_start);
    }
    if (session->rx_len < sizeof(request) + request.payload_bytes) {
        return prepare_error_and_send(
            tpcb, session, request.request_id, FPGA_STATUS_BAD_REQUEST, "incomplete request", total_start);
    }

    payload = &session->rx_buffer[sizeof(request)];
    status = fpga_runtime_dispatch(
        session->runtime,
        &request,
        payload,
        response_payload,
        FPGA_TCP_MAX_RESPONSE_PAYLOAD_BYTES,
        &response_payload_bytes);

    XTime_GetTime(&total_end);
    if (status != FPGA_STATUS_OK) {
        const char *message = status_message(status);
        return prepare_error_and_send(tpcb, session, request.request_id, status, message, total_start);
    }

    prepare_response(
        session,
        request.request_id,
        status,
        response_payload,
        response_payload_bytes,
        0U,
        ticks_to_us32(total_end - total_start));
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
    (void)len;
    return send_pending(tpcb, session);
}

static err_t recv_callback(void *arg, struct tcp_pcb *tpcb, struct pbuf *p, err_t err)
{
    fpga_tcp_session_t *session = (fpga_tcp_session_t *)arg;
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
        if (session->rx_len + q->len > FPGA_TCP_MAX_REQUEST_BYTES) {
            XTime total_start;
            XTime_GetTime(&total_start);
            pbuf_free(p);
            return prepare_error_and_send(
                tpcb, session, 0ULL, FPGA_STATUS_BAD_REQUEST, "request too large", total_start);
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

static err_t accept_callback(void *arg, struct tcp_pcb *newpcb, err_t err)
{
    fpga_runtime_t *runtime = (fpga_runtime_t *)arg;

    if (err != ERR_OK || newpcb == 0 || runtime == 0) {
        return ERR_VAL;
    }

    memset(&g_session, 0, sizeof(g_session));
    g_session.runtime = runtime;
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
    return 0;
}

void print_app_header(void)
{
    xil_printf("\r\n----- Qwen2.5 FPGA runtime TCP server -----\r\n");
    xil_printf("TCP port: %lu\r\n", (unsigned long)FPGA_PROTOCOL_PORT);
    xil_printf("Protocol: OFQWNRQ1/OFQWNRP1\r\n");
    xil_printf("Supported opcodes: PING, RUN_RMSNORM, RUN_KV_CACHE_UPDATE\r\n");
    xil_printf("Default RMSNorm TCP rows<=%lu, hidden=%lu, bf16\r\n",
               (unsigned long)FPGA_TCP_MAX_RMS_ROWS,
               (unsigned long)FPGA_HIDDEN_SIZE);
    xil_printf("Default KV/GQA TCP chunk<=%lu, q_heads=%lu, kv_heads=%lu, head_dim=%lu\r\n",
               (unsigned long)FPGA_TCP_KV_GQA_MAX_UPDATE_TOKENS,
               (unsigned long)FPGA_TCP_KV_GQA_Q_HEADS,
               (unsigned long)FPGA_TCP_KV_GQA_KV_HEADS,
               (unsigned long)FPGA_TCP_KV_GQA_HEAD_DIM);
}

int start_application(void)
{
    fpga_status_t status = fpga_runtime_init(&g_vitis_runtime);
    if (status != FPGA_STATUS_OK) {
        xil_printf("ERROR: fpga_runtime_init failed: %lu\r\n", (unsigned long)status);
        return -1;
    }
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
