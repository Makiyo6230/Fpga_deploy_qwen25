#include "fpga_runtime.h"

#include <string.h>

#include "op_kv_cache.h"
#include "op_rmsnorm.h"

#define KV_GQA_KV_HEADS 2U
#define KV_GQA_Q_HEADS 14U
#define KV_GQA_HEAD_DIM 64U
#define KV_GQA_MAX_UPDATE_TOKENS 64U
#define KV_GQA_MAX_SEQ 2048U
#define KV_GQA_FLAG_RESET_SESSION 1U
#define KV_GQA_FLAG_DEBUG_REPEAT 2U

typedef struct __attribute__((packed)) {
    uint32_t row_count;
    uint32_t hidden_size;
    uint32_t eps_bits;
    uint32_t input_bytes;
    uint32_t weight_bytes;
} rmsnorm_request_payload_t;

typedef struct __attribute__((packed)) {
    uint32_t layer_id;
    uint32_t start_pos;
    uint32_t token_count;
    uint32_t k_bytes;
    uint32_t v_bytes;
    uint32_t flags;
} kv_gqa_request_payload_t;

typedef struct __attribute__((packed)) {
    uint32_t cache_len;
    uint32_t debug_bytes;
} kv_gqa_response_payload_t;

fpga_status_t fpga_runtime_init(fpga_runtime_t *runtime)
{
    if (runtime == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    return fpga_buffers_init(&runtime->buffers);
}

static fpga_status_t dispatch_rmsnorm(
    fpga_runtime_t *runtime,
    const uint8_t *payload,
    uint32_t payload_bytes,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes)
{
    rmsnorm_request_payload_t request;
    const uint8_t *input_payload;
    const uint8_t *weight_payload;
    fpga_buffer_t input_buffer;
    fpga_buffer_t weight_buffer;
    fpga_buffer_t output_buffer;
    rmsnorm_params_t params;
    fpga_status_t status;
    uint32_t expected_input_bytes;
    uint32_t expected_payload_bytes;

    if (payload == 0 || payload_bytes < sizeof(request)) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    memcpy(&request, payload, sizeof(request));
    if (request.hidden_size != FPGA_HIDDEN_SIZE || request.row_count == 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    expected_input_bytes = request.row_count * request.hidden_size * FPGA_BF16_BYTES;
    if (request.input_bytes != expected_input_bytes ||
        request.weight_bytes != FPGA_WEIGHT_RMS_BYTES) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    expected_payload_bytes = sizeof(request) + request.input_bytes + request.weight_bytes;
    if (request.input_bytes > runtime->buffers.activation_a.bytes ||
        request.input_bytes > runtime->buffers.output.bytes ||
        request.weight_bytes > runtime->buffers.weights.bytes ||
        request.input_bytes > response_payload_capacity ||
        payload_bytes != expected_payload_bytes) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    input_payload = payload + sizeof(request);
    weight_payload = input_payload + request.input_bytes;
    memcpy(runtime->buffers.activation_a.addr, input_payload, request.input_bytes);
    memcpy(runtime->buffers.weights.addr, weight_payload, request.weight_bytes);

    input_buffer.addr = runtime->buffers.activation_a.addr;
    input_buffer.bytes = request.input_bytes;
    weight_buffer.addr = runtime->buffers.weights.addr;
    weight_buffer.bytes = request.weight_bytes;
    output_buffer.addr = runtime->buffers.output.addr;
    output_buffer.bytes = request.input_bytes;

    params.row_count = request.row_count;
    params.hidden_size = request.hidden_size;
    params.eps_bits = request.eps_bits;

    status = op_rmsnorm_run(
        &input_buffer,
        &weight_buffer,
        &output_buffer,
        &params);
    if (status != FPGA_STATUS_OK) {
        return status;
    }

    memcpy(response_payload, runtime->buffers.output.addr, request.input_bytes);
    *response_payload_bytes = request.input_bytes;
    return FPGA_STATUS_OK;
}

static fpga_status_t dispatch_kv_gqa(
    fpga_runtime_t *runtime,
    const uint8_t *payload,
    uint32_t payload_bytes,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes)
{
    kv_gqa_request_payload_t request;
    kv_gqa_response_payload_t response;
    fpga_buffer_t k_input_buffer;
    fpga_buffer_t v_input_buffer;
    fpga_buffer_t k_debug_buffer;
    fpga_buffer_t v_debug_buffer;
    kv_cache_params_t params;
    fpga_status_t status;
    const uint8_t *k_payload;
    const uint8_t *v_payload;
    uint32_t expected_bytes;
    uint32_t expected_payload_bytes;
    uint32_t debug_each_bytes = 0U;
    uint32_t debug_total_bytes = 0U;

    if (payload == 0 || payload_bytes < sizeof(request)) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    memcpy(&request, payload, sizeof(request));
    if (request.layer_id >= 24U ||
        request.token_count == 0U ||
        request.token_count > KV_GQA_MAX_UPDATE_TOKENS ||
        request.start_pos + request.token_count > KV_GQA_MAX_SEQ) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if ((request.flags & KV_GQA_FLAG_RESET_SESSION) != 0U && request.start_pos != 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if ((request.flags & KV_GQA_FLAG_DEBUG_REPEAT) != 0U &&
        request.start_pos + request.token_count > KV_GQA_MAX_UPDATE_TOKENS) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    expected_bytes = KV_GQA_KV_HEADS * request.token_count * KV_GQA_HEAD_DIM * FPGA_BF16_BYTES;
    expected_payload_bytes = sizeof(request) + request.k_bytes + request.v_bytes;
    if (request.k_bytes != expected_bytes ||
        request.v_bytes != expected_bytes ||
        payload_bytes != expected_payload_bytes) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (request.k_bytes > runtime->buffers.activation_a.bytes ||
        request.v_bytes > runtime->buffers.activation_b.bytes) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (sizeof(response) > response_payload_capacity) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    if ((request.flags & KV_GQA_FLAG_DEBUG_REPEAT) != 0U) {
        debug_each_bytes = KV_GQA_Q_HEADS * (request.start_pos + request.token_count) * KV_GQA_HEAD_DIM * FPGA_BF16_BYTES;
        debug_total_bytes = 2U * debug_each_bytes;
        if (debug_each_bytes > runtime->buffers.output.bytes ||
            debug_each_bytes > runtime->buffers.workspace.bytes ||
            sizeof(response) + debug_total_bytes > response_payload_capacity) {
            return FPGA_STATUS_BAD_REQUEST;
        }
    }

    k_payload = payload + sizeof(request);
    v_payload = k_payload + request.k_bytes;
    memcpy(runtime->buffers.activation_a.addr, k_payload, request.k_bytes);
    memcpy(runtime->buffers.activation_b.addr, v_payload, request.v_bytes);

    k_input_buffer.addr = runtime->buffers.activation_a.addr;
    k_input_buffer.bytes = request.k_bytes;
    v_input_buffer.addr = runtime->buffers.activation_b.addr;
    v_input_buffer.bytes = request.v_bytes;
    k_debug_buffer.addr = runtime->buffers.output.addr;
    k_debug_buffer.bytes = runtime->buffers.output.bytes;
    v_debug_buffer.addr = runtime->buffers.workspace.addr;
    v_debug_buffer.bytes = runtime->buffers.workspace.bytes;

    params.layer_id = request.layer_id;
    params.start_pos = request.start_pos;
    params.token_count = request.token_count;
    params.flags = request.flags;
    params.cache_len = 0U;

    status = op_kv_cache_update_run(
        &k_input_buffer,
        &v_input_buffer,
        &k_debug_buffer,
        &v_debug_buffer,
        &params);
    if (status != FPGA_STATUS_OK) {
        return status;
    }

    response.cache_len = params.cache_len;
    response.debug_bytes = debug_total_bytes;
    memcpy(response_payload, &response, sizeof(response));
    *response_payload_bytes = sizeof(response);
    if (debug_total_bytes != 0U) {
        memcpy(response_payload + *response_payload_bytes, runtime->buffers.output.addr, debug_each_bytes);
        *response_payload_bytes += debug_each_bytes;
        memcpy(response_payload + *response_payload_bytes, runtime->buffers.workspace.addr, debug_each_bytes);
        *response_payload_bytes += debug_each_bytes;
    }
    return FPGA_STATUS_OK;
}

fpga_status_t fpga_runtime_dispatch(
    fpga_runtime_t *runtime,
    const fpga_request_header_t *request,
    const uint8_t *payload,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes)
{
    if (runtime == 0 || request == 0 || response_payload == 0 || response_payload_bytes == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    *response_payload_bytes = 0U;
    switch ((fpga_opcode_t)request->opcode) {
    case FPGA_OP_PING:
        return FPGA_STATUS_OK;
    case FPGA_OP_RUN_RMSNORM:
        return dispatch_rmsnorm(
            runtime,
            payload,
            request->payload_bytes,
            response_payload,
            response_payload_capacity,
            response_payload_bytes);
    case FPGA_OP_RUN_KV_CACHE_UPDATE:
        return dispatch_kv_gqa(
            runtime,
            payload,
            request->payload_bytes,
            response_payload,
            response_payload_capacity,
            response_payload_bytes);
    default:
        return FPGA_STATUS_UNSUPPORTED;
    }
}
