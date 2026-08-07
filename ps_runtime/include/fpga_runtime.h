#ifndef FPGA_RUNTIME_H_
#define FPGA_RUNTIME_H_

#include <stdint.h>

#include "fpga_buffers.h"
#include "fpga_protocol.h"
#include "fpga_status.h"

typedef struct {
    fpga_buffer_pool_t buffers;
} fpga_runtime_t;

fpga_status_t fpga_runtime_init(fpga_runtime_t *runtime);
fpga_status_t fpga_runtime_dispatch(
    fpga_runtime_t *runtime,
    const fpga_request_header_t *request,
    const uint8_t *payload,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes,
    uint32_t *hw_time_us);
fpga_status_t fpga_tcp_server_start(fpga_runtime_t *runtime);

#endif
