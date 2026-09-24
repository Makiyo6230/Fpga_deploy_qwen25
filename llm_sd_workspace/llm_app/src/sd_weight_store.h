#ifndef SD_WEIGHT_STORE_H_
#define SD_WEIGHT_STORE_H_

#include <stdint.h>

#include "fpga_buffers.h"
#include "fpga_status.h"

typedef struct {
    fpga_buffer_t wq;
    fpga_buffer_t wk;
    fpga_buffer_t wv;
    fpga_buffer_t bq;
    fpga_buffer_t bk;
    fpga_buffer_t bv;
} sd_weight_qkv_buffers_t;

typedef struct {
    fpga_buffer_t gate;
    fpga_buffer_t up;
    fpga_buffer_t down;
} sd_weight_swiglu_buffers_t;

fpga_status_t sd_weight_store_status_json(
    char *out,
    uint32_t capacity,
    uint32_t *bytes_written);

fpga_status_t sd_weight_store_clear_cache(void);
fpga_status_t sd_weight_store_load_shared(const fpga_buffer_t *scratch);
fpga_status_t sd_weight_store_probe_shared(void);
fpga_status_t sd_weight_store_read_shared_chunk(
    const fpga_buffer_t *scratch,
    uint32_t offset,
    uint32_t bytes,
    uint32_t write_lm_head);
fpga_status_t sd_weight_store_preload_layer(uint32_t layer_id, const fpga_buffer_t *scratch);
fpga_status_t sd_weight_store_preload_final(const fpga_buffer_t *scratch);
fpga_status_t sd_weight_store_preload_rope(const fpga_buffer_t *scratch);
fpga_status_t sd_weight_store_preload_all(const fpga_buffer_t *scratch);
uint32_t sd_weight_store_model_ready(void);
fpga_status_t sd_weight_store_get_rope_slice(
    uint32_t start_pos,
    uint32_t token_count,
    fpga_buffer_t *dest);
fpga_status_t sd_weight_store_load_rms(
    uint32_t layer_id,
    uint32_t weight_kind,
    fpga_buffer_t *dest);
fpga_status_t sd_weight_store_load_qkv(
    uint32_t layer_id,
    const fpga_buffer_t *weight_pool,
    sd_weight_qkv_buffers_t *buffers);
fpga_status_t sd_weight_store_load_attention_out(
    uint32_t layer_id,
    fpga_buffer_t *dest);
fpga_status_t sd_weight_store_load_swiglu(
    uint32_t layer_id,
    const fpga_buffer_t *weight_pool,
    sd_weight_swiglu_buffers_t *buffers);

#endif
