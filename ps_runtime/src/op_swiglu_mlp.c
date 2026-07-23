#include "op_swiglu_mlp.h"

#include "ip_registry.h"

fpga_status_t op_swiglu_mlp_run(
    const fpga_buffer_t *input,
    const fpga_buffer_t *gate_weight,
    const fpga_buffer_t *up_weight,
    const fpga_buffer_t *down_weight,
    const fpga_buffer_t *output,
    const swiglu_mlp_params_t *params)
{
    const fpga_ip_entry_t *ip = fpga_ip_get(FPGA_IP_SWIGLU_MLP);
    if (input == 0 || gate_weight == 0 || up_weight == 0 || down_weight == 0 ||
        output == 0 || params == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (ip == 0 || ip->available == 0U) {
        return FPGA_STATUS_UNSUPPORTED;
    }

    fpga_flush_buffer(input);
    fpga_flush_buffer(gate_weight);
    fpga_flush_buffer(up_weight);
    fpga_flush_buffer(down_weight);
    fpga_flush_buffer(output);
    fpga_invalidate_buffer(output);
    return FPGA_STATUS_UNSUPPORTED;
}

