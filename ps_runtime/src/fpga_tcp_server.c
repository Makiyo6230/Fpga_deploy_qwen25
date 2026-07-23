#include "fpga_runtime.h"

/*
 * lwIP integration placeholder.
 *
 * Current expected flow:
 *   1. Accept TCP connection on FPGA_PROTOCOL_PORT.
 *   2. Receive fpga_request_header_t.
 *   3. Receive payload_bytes.
 *   4. Call fpga_runtime_dispatch().
 *   5. Send fpga_response_header_t and response payload.
 */

fpga_status_t fpga_tcp_server_start(fpga_runtime_t *runtime)
{
    if (runtime == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    return FPGA_STATUS_UNSUPPORTED;
}

