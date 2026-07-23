#include "op_embedding.h"

#include "ip_registry.h"

fpga_status_t op_embedding_run(
    const fpga_buffer_t *token_ids,
    const fpga_buffer_t *embedding_weight,
    const fpga_buffer_t *output,
    const embedding_params_t *params)
{
    const fpga_ip_entry_t *ip = fpga_ip_get(FPGA_IP_EMBEDDING);
    if (token_ids == 0 || embedding_weight == 0 || output == 0 || params == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (ip == 0 || ip->available == 0U) {
        return FPGA_STATUS_UNSUPPORTED;
    }

    fpga_flush_buffer(token_ids);
    fpga_flush_buffer(embedding_weight);
    fpga_flush_buffer(output);
    fpga_invalidate_buffer(output);
    return FPGA_STATUS_UNSUPPORTED;
}

