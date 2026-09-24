#include "op_attention.h"

#include "ip_registry.h"

fpga_status_t op_attention_run(
    const fpga_buffer_t *q,
    const fpga_buffer_t *k,
    const fpga_buffer_t *v,
    const fpga_buffer_t *output,
    const attention_params_t *params)
{
    const fpga_ip_entry_t *ip = fpga_ip_get(FPGA_IP_ATTENTION);
    if (q == 0 || k == 0 || v == 0 || output == 0 || params == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (ip == 0 || ip->available == 0U) {
        return FPGA_STATUS_UNSUPPORTED;
    }

    fpga_flush_buffer(q);
    fpga_flush_buffer(k);
    fpga_flush_buffer(v);
    fpga_flush_buffer(output);
    fpga_invalidate_buffer(output);
    return FPGA_STATUS_UNSUPPORTED;
}

