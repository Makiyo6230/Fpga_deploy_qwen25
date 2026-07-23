#include "op_kv_cache.h"

#include "ip_registry.h"

fpga_status_t op_kv_cache_update_run(
    const fpga_buffer_t *k_input,
    const fpga_buffer_t *v_input,
    const fpga_buffer_t *k_cache,
    const fpga_buffer_t *v_cache,
    const kv_cache_params_t *params)
{
    const fpga_ip_entry_t *ip = fpga_ip_get(FPGA_IP_KV_CACHE);
    if (k_input == 0 || v_input == 0 || k_cache == 0 || v_cache == 0 || params == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (ip == 0 || ip->available == 0U) {
        return FPGA_STATUS_UNSUPPORTED;
    }

    fpga_flush_buffer(k_input);
    fpga_flush_buffer(v_input);
    fpga_flush_buffer(k_cache);
    fpga_flush_buffer(v_cache);
    fpga_invalidate_buffer(k_cache);
    fpga_invalidate_buffer(v_cache);
    return FPGA_STATUS_UNSUPPORTED;
}

