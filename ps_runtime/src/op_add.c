#include "op_add.h"

#include "ip_registry.h"

fpga_status_t op_add_run(
    const fpga_buffer_t *input0,
    const fpga_buffer_t *input1,
    const fpga_buffer_t *output,
    const add_params_t *params)
{
    const fpga_ip_entry_t *ip = fpga_ip_get(FPGA_IP_ADD);
    if (input0 == 0 || input1 == 0 || output == 0 || params == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (ip == 0 || ip->available == 0U) {
        return FPGA_STATUS_UNSUPPORTED;
    }

    fpga_flush_buffer(input0);
    fpga_flush_buffer(input1);
    fpga_flush_buffer(output);
    fpga_invalidate_buffer(output);
    return FPGA_STATUS_UNSUPPORTED;
}

