#include "fpga_runtime.h"

#include <string.h>

#include "op_rmsnorm.h"

typedef struct __attribute__((packed)) {
    uint32_t row_count;
    uint32_t hidden_size;
    uint32_t eps_bits;
    uint32_t input_bytes;
    uint32_t weight_bytes;
} rmsnorm_request_payload_t;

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

    if (payload_bytes < sizeof(request)) {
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
    if (request.input_bytes > runtime->buffers.activation_a.bytes ||
        request.input_bytes > runtime->buffers.output.bytes ||
        request.weight_bytes > runtime->buffers.weights.bytes ||
        payload_bytes < sizeof(request) + request.input_bytes + request.weight_bytes) {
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

fpga_status_t fpga_runtime_dispatch(
    fpga_runtime_t *runtime,
    const fpga_request_header_t *request,
    const uint8_t *payload,
    uint8_t *response_payload,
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
        return dispatch_rmsnorm(runtime, payload, request->payload_bytes, response_payload, response_payload_bytes);
    default:
        return FPGA_STATUS_UNSUPPORTED;
    }
}
