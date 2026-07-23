#include "op_attention_value.h"

#include "ip_registry.h"

fpga_status_t op_attention_value_run(
    const fpga_buffer_t *prob_input,
    const fpga_buffer_t *v_input,
    const fpga_buffer_t *output,
    const attention_value_params_t *params)
{
    const fpga_ip_entry_t *ip = fpga_ip_get(FPGA_IP_ATTENTION_VALUE);
    if (prob_input == 0 || v_input == 0 || output == 0 || params == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (ip == 0 || ip->available == 0U) {
        return FPGA_STATUS_UNSUPPORTED;
    }

    fpga_flush_buffer(prob_input);
    fpga_flush_buffer(v_input);
    fpga_flush_buffer(output);
    fpga_invalidate_buffer(output);
    return FPGA_STATUS_UNSUPPORTED;
}

