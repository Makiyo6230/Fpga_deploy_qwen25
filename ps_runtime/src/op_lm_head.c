#include "op_lm_head.h"

#include "ip_registry.h"

fpga_status_t op_lm_head_run(
    const fpga_buffer_t *hidden,
    const fpga_buffer_t *weight,
    const fpga_buffer_t *output,
    const lm_head_params_t *params)
{
    const fpga_ip_entry_t *ip = fpga_ip_get(FPGA_IP_LM_HEAD);
    if (hidden == 0 || weight == 0 || output == 0 || params == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (ip == 0 || ip->available == 0U) {
        return FPGA_STATUS_UNSUPPORTED;
    }

    fpga_flush_buffer(hidden);
    fpga_flush_buffer(weight);
    fpga_flush_buffer(output);
    fpga_invalidate_buffer(output);
    return FPGA_STATUS_UNSUPPORTED;
}

