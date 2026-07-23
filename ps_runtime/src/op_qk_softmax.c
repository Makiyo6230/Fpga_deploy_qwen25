#include "op_qk_softmax.h"

#include "ip_registry.h"

fpga_status_t op_qk_softmax_run(
    const fpga_buffer_t *q_input,
    const fpga_buffer_t *k_input,
    const fpga_buffer_t *mask,
    const fpga_buffer_t *prob_output,
    const qk_softmax_params_t *params)
{
    const fpga_ip_entry_t *ip = fpga_ip_get(FPGA_IP_QK_SOFTMAX);
    if (q_input == 0 || k_input == 0 || prob_output == 0 || params == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (ip == 0 || ip->available == 0U) {
        return FPGA_STATUS_UNSUPPORTED;
    }

    fpga_flush_buffer(q_input);
    fpga_flush_buffer(k_input);
    if (mask != 0) {
        fpga_flush_buffer(mask);
    }
    fpga_flush_buffer(prob_output);
    fpga_invalidate_buffer(prob_output);
    return FPGA_STATUS_UNSUPPORTED;
}

