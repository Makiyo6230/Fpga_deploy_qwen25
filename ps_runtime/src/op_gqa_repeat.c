#include "op_gqa_repeat.h"

#include "ip_registry.h"

fpga_status_t op_gqa_repeat_run(
    const fpga_buffer_t *kv_input,
    const fpga_buffer_t *kv_output,
    const gqa_repeat_params_t *params)
{
    const fpga_ip_entry_t *ip = fpga_ip_get(FPGA_IP_GQA_REPEAT);
    if (kv_input == 0 || kv_output == 0 || params == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (ip == 0 || ip->available == 0U) {
        return FPGA_STATUS_UNSUPPORTED;
    }

    fpga_flush_buffer(kv_input);
    fpga_flush_buffer(kv_output);
    fpga_invalidate_buffer(kv_output);
    return FPGA_STATUS_UNSUPPORTED;
}

