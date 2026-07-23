#include "op_rope.h"

#include "ip_registry.h"

fpga_status_t op_rope_run(
    const fpga_buffer_t *q_input,
    const fpga_buffer_t *k_input,
    const fpga_buffer_t *rope_table,
    const fpga_buffer_t *q_output,
    const fpga_buffer_t *k_output,
    const rope_params_t *params)
{
    const fpga_ip_entry_t *ip = fpga_ip_get(FPGA_IP_ROPE);
    if (q_input == 0 || k_input == 0 || rope_table == 0 ||
        q_output == 0 || k_output == 0 || params == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (ip == 0 || ip->available == 0U) {
        return FPGA_STATUS_UNSUPPORTED;
    }

    fpga_flush_buffer(q_input);
    fpga_flush_buffer(k_input);
    fpga_flush_buffer(rope_table);
    fpga_flush_buffer(q_output);
    fpga_flush_buffer(k_output);
    fpga_invalidate_buffer(q_output);
    fpga_invalidate_buffer(k_output);
    return FPGA_STATUS_UNSUPPORTED;
}

