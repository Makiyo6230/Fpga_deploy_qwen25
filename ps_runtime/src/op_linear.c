#include "op_linear.h"

#include "ip_registry.h"

fpga_status_t op_linear_run(
    const fpga_buffer_t *input,
    const fpga_buffer_t *weight,
    const fpga_buffer_t *output,
    const linear_params_t *params)
{
    const fpga_ip_entry_t *ip = fpga_ip_get(FPGA_IP_LINEAR);
    if (input == 0 || weight == 0 || output == 0 || params == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (ip == 0 || ip->available == 0U) {
        return FPGA_STATUS_UNSUPPORTED;
    }

    fpga_flush_buffer(input);
    fpga_flush_buffer(weight);
    fpga_flush_buffer(output);
    fpga_invalidate_buffer(output);
    return FPGA_STATUS_UNSUPPORTED;
}

