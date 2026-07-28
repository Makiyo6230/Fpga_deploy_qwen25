/*
 * Module 11 raw TCP service for the AXU9EGB PS.
 *
 * Replace the Vitis lwip_echo_server src/echo.c with this file.
 *
 * Protocol (little-endian, BF16 uint16 payloads):
 * request  = 8B "OFM11RQ1" + u64 request_id + u32 T + u32 hidden_size
 *          + u32 residual_bytes + u32 attention_bytes + u32 flags
 *          + residual_bf16[T,896] + attention_bf16[T,896]
 * response = 8B "OFM11RP1" + u64 request_id + u32 status + u32 output_bytes
 *          + u32 hw_time_us + u32 total_time_us + output_bf16[T,896]
 */

#include <stdint.h>
#include <string.h>

#include "lwip/err.h"
#include "lwip/mem.h"
#include "lwip/tcp.h"
#include "xattention_residual_add.h"
#include "xil_cache.h"
#include "xil_printf.h"
#include "xparameters.h"
#include "xtime_l.h"

#ifndef M11_DEVICE_ID
#if defined(XPAR_XATTENTION_RESIDUAL_ADD_0_DEVICE_ID)
#define M11_DEVICE_ID XPAR_XATTENTION_RESIDUAL_ADD_0_DEVICE_ID
#elif defined(XPAR_ATTENTION_RESIDUAL_A_0_DEVICE_ID)
#define M11_DEVICE_ID XPAR_ATTENTION_RESIDUAL_A_0_DEVICE_ID
#else
#error "Cannot find Module 11 HLS IP device ID macro in xparameters.h"
#endif
#endif

#define M11_RAW_PORT 50053U
#define M11_MAX_T 36U
#define M11_HIDDEN_SIZE 896U
#define M11_ELEMENT_BYTES 2U
#define M11_MAX_ELEMENTS (M11_MAX_T * M11_HIDDEN_SIZE)
#define M11_MAX_TENSOR_BYTES (M11_MAX_ELEMENTS * M11_ELEMENT_BYTES)
#define M11_REQUEST_MAGIC "OFM11RQ1"
#define M11_RESPONSE_MAGIC "OFM11RP1"
#define M11_STATUS_OK 0U
#define M11_STATUS_ERROR 1U
#define M11_IP_TIMEOUT_POLLS 100000000U

typedef struct __attribute__((packed)) {
    uint8_t magic[8];
    uint64_t request_id;
    uint32_t token_count;
    uint32_t hidden_size;
    uint32_t residual_bytes;
    uint32_t attention_bytes;
    uint32_t flags;
} m11_raw_request_header_t;

typedef struct __attribute__((packed)) {
    uint8_t magic[8];
    uint64_t request_id;
    uint32_t status;
    uint32_t output_bytes;
    uint32_t hw_time_us;
    uint32_t total_time_us;
} m11_raw_response_header_t;

#define M11_MAX_REQUEST_BYTES \
    (sizeof(m11_raw_request_header_t) + 2U * M11_MAX_TENSOR_BYTES)
#define M11_MAX_RESPONSE_BYTES \
    (sizeof(m11_raw_response_header_t) + M11_MAX_TENSOR_BYTES)

typedef struct {
    uint8_t rx_buffer[M11_MAX_REQUEST_BYTES] __attribute__((aligned(64)));
    uint8_t tx_buffer[M11_MAX_RESPONSE_BYTES] __attribute__((aligned(64)));
    uint32_t rx_len;
    uint32_t expected_len;
    uint32_t tx_len;
    uint32_t tx_offset;
    uint8_t request_processed;
} m11_tcp_session_t;

static XAttention_residual_add m11_ip;
static int m11_ip_ready;
static int m11_session_active;
static uint16_t residual_buf[M11_MAX_ELEMENTS] __attribute__((aligned(64)));
static uint16_t attention_buf[M11_MAX_ELEMENTS] __attribute__((aligned(64)));
static uint16_t output_buf[M11_MAX_ELEMENTS] __attribute__((aligned(64)));

static uint32_t ticks_to_us32(XTime ticks)
{
    const uint64_t us =
        ((uint64_t)ticks * 1000000ULL) / (uint64_t)COUNTS_PER_SECOND;
    return us > 0xFFFFFFFFULL ? 0xFFFFFFFFU : (uint32_t)us;
}

static int init_m11_ip(void)
{
    const int status =
        XAttention_residual_add_Initialize(&m11_ip, M11_DEVICE_ID);
    if (status != XST_SUCCESS) {
        xil_printf("ERROR: Module 11 IP init failed: %d\r\n", status);
        return -1;
    }
    m11_ip_ready = 1;
    return 0;
}

static err_t send_pending(struct tcp_pcb *tpcb, m11_tcp_session_t *session)
{
    while (session->tx_offset < session->tx_len) {
        const uint32_t remaining = session->tx_len - session->tx_offset;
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

        err = tcp_write(tpcb, &session->tx_buffer[session->tx_offset],
                        chunk, TCP_WRITE_FLAG_COPY);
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
    m11_tcp_session_t *session,
    uint64_t request_id,
    uint32_t status,
    const uint8_t *payload,
    uint32_t payload_len,
    uint32_t hw_time_us,
    uint32_t total_time_us)
{
    m11_raw_response_header_t header;

    memcpy(header.magic, M11_RESPONSE_MAGIC, 8);
    header.request_id = request_id;
    header.status = status;
    header.output_bytes = payload_len;
    header.hw_time_us = hw_time_us;
    header.total_time_us = total_time_us;

    memcpy(session->tx_buffer, &header, sizeof(header));
    if (payload != NULL && payload_len != 0U) {
        memcpy(&session->tx_buffer[sizeof(header)], payload, payload_len);
    }
    session->tx_len = (uint32_t)sizeof(header) + payload_len;
    session->tx_offset = 0U;
}

static err_t prepare_error(
    struct tcp_pcb *tpcb,
    m11_tcp_session_t *session,
    uint64_t request_id,
    const char *message,
    XTime total_start)
{
    XTime total_end;

    XTime_GetTime(&total_end);
    prepare_response(session, request_id, M11_STATUS_ERROR,
                     (const uint8_t *)message, (uint32_t)strlen(message),
                     0U, ticks_to_us32(total_end - total_start));
    session->request_processed = 1U;
    return send_pending(tpcb, session);
}

static int run_m11_ip(
    uint32_t token_count,
    const uint8_t *residual_payload,
    const uint8_t *attention_payload,
    uint32_t *hw_time_us,
    uint32_t *total_time_us)
{
    const uint32_t active_bytes =
        token_count * M11_HIDDEN_SIZE * M11_ELEMENT_BYTES;
    XTime total_start;
    XTime total_end;
    XTime hw_start;
    XTime hw_end;
    uint32_t polls = 0U;

    if (!m11_ip_ready) {
        return -1;
    }

    XTime_GetTime(&total_start);
    memcpy(residual_buf, residual_payload, active_bytes);
    memcpy(attention_buf, attention_payload, active_bytes);
    memset(output_buf, 0, active_bytes);

    Xil_DCacheFlushRange((INTPTR)residual_buf, active_bytes);
    Xil_DCacheFlushRange((INTPTR)attention_buf, active_bytes);
    Xil_DCacheFlushRange((INTPTR)output_buf, active_bytes);

    XAttention_residual_add_Set_residual(
        &m11_ip, (uint64_t)(UINTPTR)residual_buf);
    XAttention_residual_add_Set_attention(
        &m11_ip, (uint64_t)(UINTPTR)attention_buf);
    XAttention_residual_add_Set_output_r(
        &m11_ip, (uint64_t)(UINTPTR)output_buf);
    XAttention_residual_add_Set_T(&m11_ip, token_count);

    XTime_GetTime(&hw_start);
    XAttention_residual_add_Start(&m11_ip);
    while (!XAttention_residual_add_IsDone(&m11_ip)) {
        if (++polls > M11_IP_TIMEOUT_POLLS) {
            return -2;
        }
    }
    XTime_GetTime(&hw_end);

    Xil_DCacheInvalidateRange((INTPTR)output_buf, active_bytes);
    XTime_GetTime(&total_end);

    *hw_time_us = ticks_to_us32(hw_end - hw_start);
    *total_time_us = ticks_to_us32(total_end - total_start);
    return 0;
}

static err_t process_request(
    struct tcp_pcb *tpcb, m11_tcp_session_t *session)
{
    m11_raw_request_header_t request;
    XTime total_start;
    const uint8_t *residual_payload;
    const uint8_t *attention_payload;
    uint32_t tensor_bytes;
    uint32_t hw_time_us = 0U;
    uint32_t total_time_us = 0U;
    int status;

    XTime_GetTime(&total_start);
    memcpy(&request, session->rx_buffer, sizeof(request));

    if (memcmp(request.magic, M11_REQUEST_MAGIC, 8) != 0) {
        return prepare_error(tpcb, session, request.request_id,
                             "bad request magic", total_start);
    }
    if (request.token_count == 0U || request.token_count > M11_MAX_T) {
        return prepare_error(tpcb, session, request.request_id,
                             "T outside supported range", total_start);
    }
    if (request.hidden_size != M11_HIDDEN_SIZE) {
        return prepare_error(tpcb, session, request.request_id,
                             "hidden_size mismatch", total_start);
    }

    tensor_bytes =
        request.token_count * M11_HIDDEN_SIZE * M11_ELEMENT_BYTES;
    if (request.residual_bytes != tensor_bytes ||
        request.attention_bytes != tensor_bytes) {
        return prepare_error(tpcb, session, request.request_id,
                             "tensor byte count mismatch", total_start);
    }

    residual_payload = &session->rx_buffer[sizeof(request)];
    attention_payload = residual_payload + request.residual_bytes;
    status = run_m11_ip(request.token_count, residual_payload,
                        attention_payload, &hw_time_us, &total_time_us);
    if (status == -1) {
        return prepare_error(tpcb, session, request.request_id,
                             "Module 11 IP is not ready", total_start);
    }
    if (status == -2) {
        return prepare_error(tpcb, session, request.request_id,
                             "Module 11 IP timeout", total_start);
    }
    if (status != 0) {
        return prepare_error(tpcb, session, request.request_id,
                             "Module 11 IP failed", total_start);
    }

    prepare_response(session, request.request_id, M11_STATUS_OK,
                     (const uint8_t *)output_buf, tensor_bytes,
                     hw_time_us, total_time_us);
    session->request_processed = 1U;
    xil_printf("m11 T=%lu hw_us=%lu total_us=%lu\r\n",
               (unsigned long)request.token_count,
               (unsigned long)hw_time_us,
               (unsigned long)total_time_us);
    return send_pending(tpcb, session);
}

static void update_expected_len(m11_tcp_session_t *session)
{
    m11_raw_request_header_t request;
    uint64_t expected;

    if (session->expected_len != 0U ||
        session->rx_len < (uint32_t)sizeof(request)) {
        return;
    }

    memcpy(&request, session->rx_buffer, sizeof(request));
    expected = (uint64_t)sizeof(request) +
               (uint64_t)request.residual_bytes +
               (uint64_t)request.attention_bytes;
    if (expected > M11_MAX_REQUEST_BYTES) {
        session->expected_len = (uint32_t)sizeof(request);
    } else {
        session->expected_len = (uint32_t)expected;
    }
}

static err_t sent_callback(void *arg, struct tcp_pcb *tpcb, u16_t len)
{
    (void)len;
    return send_pending(tpcb, (m11_tcp_session_t *)arg);
}

static void error_callback(void *arg, err_t err)
{
    m11_tcp_session_t *session = (m11_tcp_session_t *)arg;
    xil_printf("m11 TCP abort: %d\r\n", err);
    if (session != NULL) {
        mem_free(session);
    }
    m11_session_active = 0;
}

err_t recv_callback(void *arg, struct tcp_pcb *tpcb,
                    struct pbuf *p, err_t err)
{
    m11_tcp_session_t *session = (m11_tcp_session_t *)arg;
    struct pbuf *q;

    if (p == NULL) {
        err_t close_status;
        tcp_recv(tpcb, NULL);
        tcp_sent(tpcb, NULL);
        tcp_err(tpcb, NULL);
        tcp_arg(tpcb, NULL);
        close_status = tcp_close(tpcb);
        if (close_status != ERR_OK) {
            tcp_abort(tpcb);
        }
        mem_free(session);
        m11_session_active = 0;
        return ERR_OK;
    }
    if (err != ERR_OK) {
        pbuf_free(p);
        return err;
    }

    tcp_recved(tpcb, p->tot_len);
    if (session->request_processed) {
        pbuf_free(p);
        return ERR_OK;
    }

    for (q = p; q != NULL; q = q->next) {
        if (session->rx_len + q->len > M11_MAX_REQUEST_BYTES) {
            pbuf_free(p);
            return prepare_error(tpcb, session, 0ULL,
                                 "request too large", 0);
        }
        memcpy(&session->rx_buffer[session->rx_len],
               q->payload, q->len);
        session->rx_len += q->len;
    }
    pbuf_free(p);

    update_expected_len(session);
    if (session->expected_len != 0U &&
        session->rx_len >= session->expected_len) {
        return process_request(tpcb, session);
    }
    return ERR_OK;
}

err_t accept_callback(void *arg, struct tcp_pcb *newpcb, err_t err)
{
    m11_tcp_session_t *session;

    (void)arg;
    if (err != ERR_OK || newpcb == NULL) {
        return ERR_VAL;
    }
    if (m11_session_active) {
        tcp_abort(newpcb);
        return ERR_ABRT;
    }

    session = (m11_tcp_session_t *)mem_malloc(sizeof(*session));
    if (session == NULL) {
        tcp_abort(newpcb);
        return ERR_ABRT;
    }
    memset(session, 0, sizeof(*session));
    m11_session_active = 1;
    tcp_arg(newpcb, session);
    tcp_recv(newpcb, recv_callback);
    tcp_sent(newpcb, sent_callback);
    tcp_err(newpcb, error_callback);
    return ERR_OK;
}

int transfer_data(void)
{
    return 0;
}

void print_app_header(void)
{
    xil_printf("\r\n----- Module 11 raw TCP server -----\r\n");
    xil_printf("TCP port: %lu\r\n", (unsigned long)M11_RAW_PORT);
    xil_printf("Shape: 1<=T<=%lu, hidden=%lu, bf16\r\n",
               (unsigned long)M11_MAX_T,
               (unsigned long)M11_HIDDEN_SIZE);
}

int start_application(void)
{
    struct tcp_pcb *pcb;
    err_t err;

    if (init_m11_ip() != 0) {
        return -1;
    }

    pcb = tcp_new_ip_type(IPADDR_TYPE_ANY);
    if (pcb == NULL) {
        xil_printf("ERROR: tcp_new failed\r\n");
        return -2;
    }

    err = tcp_bind(pcb, IP_ANY_TYPE, M11_RAW_PORT);
    if (err != ERR_OK) {
        xil_printf("ERROR: bind port %lu failed: %d\r\n",
                   (unsigned long)M11_RAW_PORT, err);
        tcp_abort(pcb);
        return -3;
    }

    pcb = tcp_listen(pcb);
    if (pcb == NULL) {
        xil_printf("ERROR: tcp_listen failed\r\n");
        return -4;
    }

    tcp_accept(pcb, accept_callback);
    xil_printf("Module 11 raw server started @ port %lu\r\n",
               (unsigned long)M11_RAW_PORT);
    return 0;
}
