#include "op_qkv_projection.h"

#include "ip_registry.h"

fpga_status_t op_qkv_projection_run(
    const fpga_buffer_t *input,
    const fpga_buffer_t *q_weight,
    const fpga_buffer_t *k_weight,
    const fpga_buffer_t *v_weight,
    const fpga_buffer_t *q_output,
    const fpga_buffer_t *k_output,
    const fpga_buffer_t *v_output,
    const qkv_projection_params_t *params)
{
    const fpga_ip_entry_t *ip = fpga_ip_get(FPGA_IP_QKV_PROJECTION);
    if (input == 0 || q_weight == 0 || k_weight == 0 || v_weight == 0 ||
        q_output == 0 || k_output == 0 || v_output == 0 || params == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (ip == 0 || ip->available == 0U) {
        return FPGA_STATUS_UNSUPPORTED;
    }

    fpga_flush_buffer(input);
    fpga_flush_buffer(q_weight);
    fpga_flush_buffer(k_weight);
    fpga_flush_buffer(v_weight);
    fpga_flush_buffer(q_output);
    fpga_flush_buffer(k_output);
    fpga_flush_buffer(v_output);
    fpga_invalidate_buffer(q_output);
    fpga_invalidate_buffer(k_output);
    fpga_invalidate_buffer(v_output);
    return FPGA_STATUS_UNSUPPORTED;
}

