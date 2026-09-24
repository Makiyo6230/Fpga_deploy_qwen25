#ifndef OP_KV_CACHE_H_
#define OP_KV_CACHE_H_

#include <stdint.h>

#include "fpga_buffers.h"
#include "fpga_status.h"

typedef struct {
    uint32_t layer_id;
    uint32_t start_pos;
    uint32_t token_count;
    uint32_t flags;
    uint32_t cache_len;
} kv_cache_params_t;

fpga_status_t op_kv_cache_update_run(
    const fpga_buffer_t *k_input,
    const fpga_buffer_t *v_input,
    fpga_buffer_t *k_debug,
    fpga_buffer_t *v_debug,
    kv_cache_params_t *params);

#endif
