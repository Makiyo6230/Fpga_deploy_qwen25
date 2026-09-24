#include "op_mlp.h"

#include "ip_registry.h"

fpga_status_t op_mlp_run(
    const fpga_buffer_t *input,
    const fpga_buffer_t *w1,
    const fpga_buffer_t *w2,
    const fpga_buffer_t *output,
    const mlp_params_t *params)
{
    const fpga_ip_entry_t *ip = fpga_ip_get(FPGA_IP_MLP);
    if (input == 0 || w1 == 0 || w2 == 0 || output == 0 || params == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (ip == 0 || ip->available == 0U) {
        return FPGA_STATUS_UNSUPPORTED;
    }

    fpga_flush_buffer(input);
    fpga_flush_buffer(w1);
    fpga_flush_buffer(w2);
    fpga_flush_buffer(output);
    fpga_invalidate_buffer(output);
    return FPGA_STATUS_UNSUPPORTED;
}

