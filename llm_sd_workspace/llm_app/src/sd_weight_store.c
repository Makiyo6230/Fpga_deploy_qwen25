#include "sd_weight_store.h"

#include <stdio.h>
#include <string.h>

#include "fpga_protocol.h"
#include "fpga_model_memory_map.h"
#include "op_lm_head.h"

#if defined(__has_include)
#if __has_include("ff.h")
#define SD_WEIGHT_HAVE_XILFFS 1
#endif
#endif

#ifndef SD_WEIGHT_HAVE_XILFFS
#define SD_WEIGHT_HAVE_XILFFS 0
#endif

#define SD_WEIGHT_NUM_LAYERS FPGA_MODEL_LAYER_COUNT
#define SD_WEIGHT_HIDDEN 896U
#define SD_WEIGHT_INTERMEDIATE 4864U
#define SD_WEIGHT_BF16_BYTES 2U
#define SD_WEIGHT_RMS_BYTES (SD_WEIGHT_HIDDEN * SD_WEIGHT_BF16_BYTES)
#define SD_WEIGHT_Q_BYTES (SD_WEIGHT_HIDDEN * SD_WEIGHT_HIDDEN * SD_WEIGHT_BF16_BYTES)
#define SD_WEIGHT_KV_BYTES (2U * 64U * SD_WEIGHT_HIDDEN * SD_WEIGHT_BF16_BYTES)
#define SD_WEIGHT_Q_BIAS_BYTES (SD_WEIGHT_HIDDEN * SD_WEIGHT_BF16_BYTES)
#define SD_WEIGHT_KV_BIAS_BYTES (2U * 64U * SD_WEIGHT_BF16_BYTES)
#define SD_WEIGHT_SWIGLU_ONE_BYTES \
    (SD_WEIGHT_INTERMEDIATE * SD_WEIGHT_HIDDEN * SD_WEIGHT_BF16_BYTES)
#define SD_WEIGHT_SHARED_FILE "shared_embedding_lm_head.fp16.bin"
#define SD_WEIGHT_ROPE_COS_FILE "rope_cos.bf16.bin"
#define SD_WEIGHT_ROPE_SIN_FILE "rope_sin.bf16.bin"
#define SD_WEIGHT_ROPE_MAX_SEQ_LEN 2048U
#define SD_WEIGHT_ROPE_HEAD_DIM 64U
#define SD_WEIGHT_ROPE_TABLE_BYTES ((uint32_t)FPGA_MODEL_ROPE_TABLE_BYTES)
#define SD_WEIGHT_MAX_PATH 128U
#define SD_WEIGHT_SHARED_CHUNK_BYTES (16U * 1024U * 1024U)
#define SD_WEIGHT_LAYER_BASE_ADDR FPGA_MODEL_LAYER_BASE_ADDR
#define SD_WEIGHT_LAYER_STRIDE_BYTES FPGA_MODEL_LAYER_STRIDE_BYTES
#define SD_WEIGHT_FINAL_NORM_ADDR FPGA_MODEL_FINAL_NORM_ADDR
#define SD_WEIGHT_ROPE_COS_ADDR FPGA_MODEL_ROPE_COS_ADDR
#define SD_WEIGHT_ROPE_SIN_ADDR FPGA_MODEL_ROPE_SIN_ADDR
#define SD_WEIGHT_LAYER_PRELOAD_MASK ((1UL << SD_WEIGHT_NUM_LAYERS) - 1UL)
#define SD_WEIGHT_OFF_QKV_WQ 0x000000ULL
#define SD_WEIGHT_OFF_QKV_WK 0x188000ULL
#define SD_WEIGHT_OFF_QKV_WV 0x1C0000ULL
#define SD_WEIGHT_OFF_QKV_BQ 0x1F8000ULL
#define SD_WEIGHT_OFF_QKV_BK 0x1F8700ULL
#define SD_WEIGHT_OFF_QKV_BV 0x1F8800ULL
#define SD_WEIGHT_OFF_ATTN_OUT 0x200000ULL
#define SD_WEIGHT_OFF_MLP_GATE 0x388000ULL
#define SD_WEIGHT_OFF_MLP_UP 0xBD8000ULL
#define SD_WEIGHT_OFF_MLP_DOWN 0x1428000ULL
#define SD_WEIGHT_OFF_RMS_IN 0x1C78000ULL
#define SD_WEIGHT_OFF_RMS_POST 0x1C78700ULL

typedef struct {
    uint32_t have_xilffs;
    uint32_t mounted;
    uint32_t shared_loaded;
    uint32_t all_preloaded;
    uint32_t final_norm_preloaded;
    uint32_t rope_loaded;
    uint32_t layer_preloaded_mask;
    uint32_t files_loaded;
    uint64_t bytes_loaded;
    uint32_t preload_files;
    uint64_t preload_bytes;
    uint32_t preload_ms;
    uint32_t last_status;
    uint32_t last_fr;
    uint32_t last_ms;
    uint32_t last_bytes;
    char drive[8];
    char base_dir[32];
    char last_path[SD_WEIGHT_MAX_PATH];
} sd_weight_state_t;

static sd_weight_state_t g_sd_state = {
    SD_WEIGHT_HAVE_XILFFS,
    0U,
    0U,
    0U,
    0U,
    0U,
    0U,
    0U,
    0ULL,
    0U,
    0ULL,
    0U,
    FPGA_STATUS_UNSUPPORTED,
    0U,
    0U,
    0U,
    "",
    "",
    ""
};

#if SD_WEIGHT_HAVE_XILFFS
#include "ff.h"
#include "xtime_l.h"

static FATFS g_fatfs;

static uint32_t ticks_to_ms(XTime ticks)
{
    const uint64_t ms = ((uint64_t)ticks * 1000ULL) / (uint64_t)COUNTS_PER_SECOND;
    return ms > 0xFFFFFFFFULL ? 0xFFFFFFFFU : (uint32_t)ms;
}

static void set_last(uint32_t status, FRESULT fr, const char *path, uint32_t bytes, uint32_t ms)
{
    g_sd_state.last_status = status;
    g_sd_state.last_fr = (uint32_t)fr;
    g_sd_state.last_bytes = bytes;
    g_sd_state.last_ms = ms;
    if (path != 0) {
        (void)snprintf(g_sd_state.last_path, sizeof(g_sd_state.last_path), "%s", path);
    }
}

static void *addr_to_ptr(uint64_t addr)
{
    return (void *)(uintptr_t)addr;
}

static uint64_t layer_addr(uint32_t layer_id, uint64_t offset)
{
    return SD_WEIGHT_LAYER_BASE_ADDR +
           ((uint64_t)layer_id * SD_WEIGHT_LAYER_STRIDE_BYTES) +
           offset;
}

static fpga_buffer_t buffer_at(uint64_t addr, uint32_t bytes)
{
    fpga_buffer_t buffer;
    buffer.addr = addr_to_ptr(addr);
    buffer.bytes = bytes;
    return buffer;
}

static uint32_t layer_is_preloaded(uint32_t layer_id)
{
    if (layer_id >= SD_WEIGHT_NUM_LAYERS) {
        return 0U;
    }
    return (g_sd_state.layer_preloaded_mask & (1UL << layer_id)) != 0U;
}

static void refresh_all_preloaded(void)
{
    g_sd_state.all_preloaded =
        (g_sd_state.shared_loaded != 0U &&
         g_sd_state.final_norm_preloaded != 0U &&
         g_sd_state.rope_loaded != 0U &&
         g_sd_state.layer_preloaded_mask == SD_WEIGHT_LAYER_PRELOAD_MASK) ? 1U : 0U;
}

static FRESULT stat_weight_file(const char *name, FILINFO *info, char *full_path, uint32_t capacity)
{
    static const char *const base_candidates[] = {
        "qwen25_weights/",
        "",
        "QWEN25_WEIGHTS/",
        "qwen25/"
    };
    uint32_t i;
    FRESULT fr;

    for (i = 0U; i < (uint32_t)(sizeof(base_candidates) / sizeof(base_candidates[0])); ++i) {
        (void)snprintf(
            full_path,
            capacity,
            "%s%s%s",
            g_sd_state.drive,
            base_candidates[i],
            name);
        fr = f_stat(full_path, info);
        if (fr == FR_OK) {
            (void)snprintf(g_sd_state.base_dir, sizeof(g_sd_state.base_dir), "%s", base_candidates[i]);
            return FR_OK;
        }
    }
    return fr;
}

static fpga_status_t mount_once(void)
{
    static const char *const drive_candidates[] = {
        "0:/",
#if FF_VOLUMES > 1
        "1:/",
#endif
#if FF_VOLUMES > 2
        "2:/"
#endif
    };
    FILINFO info;
    char path[SD_WEIGHT_MAX_PATH];
    uint32_t i;
    FRESULT fr = FR_INVALID_DRIVE;

    if (g_sd_state.mounted != 0U) {
        return FPGA_STATUS_OK;
    }

    for (i = 0U; i < (uint32_t)(sizeof(drive_candidates) / sizeof(drive_candidates[0])); ++i) {
        fr = f_mount(&g_fatfs, drive_candidates[i], 1U);
        if (fr != FR_OK) {
            set_last(FPGA_STATUS_ERROR, fr, drive_candidates[i], 0U, 0U);
            continue;
        }
        (void)snprintf(g_sd_state.drive, sizeof(g_sd_state.drive), "%s", drive_candidates[i]);
        fr = stat_weight_file(SD_WEIGHT_SHARED_FILE, &info, path, sizeof(path));
        if (fr == FR_OK) {
            g_sd_state.mounted = 1U;
            set_last(FPGA_STATUS_OK, FR_OK, path, 0U, 0U);
            return FPGA_STATUS_OK;
        }
        set_last(FPGA_STATUS_ERROR, fr, path, 0U, 0U);
    }

    return FPGA_STATUS_ERROR;
}

static fpga_status_t read_file_exact(const char *name, void *dest, uint32_t expected_bytes)
{
    FIL fil;
    FILINFO info;
    FRESULT fr;
    UINT got = 0U;
    char path[SD_WEIGHT_MAX_PATH];
    XTime start;
    XTime end;

    if (dest == 0 || expected_bytes == 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (mount_once() != FPGA_STATUS_OK) {
        return FPGA_STATUS_ERROR;
    }

    fr = stat_weight_file(name, &info, path, sizeof(path));
    if (fr != FR_OK) {
        set_last(FPGA_STATUS_ERROR, fr, path, 0U, 0U);
        return FPGA_STATUS_ERROR;
    }
    if ((uint64_t)info.fsize != (uint64_t)expected_bytes) {
        set_last(FPGA_STATUS_BAD_REQUEST, FR_OK, path, (uint32_t)info.fsize, 0U);
        return FPGA_STATUS_BAD_REQUEST;
    }

    XTime_GetTime(&start);
    fr = f_open(&fil, path, FA_READ);
    if (fr != FR_OK) {
        set_last(FPGA_STATUS_ERROR, fr, path, 0U, 0U);
        return FPGA_STATUS_ERROR;
    }
    fr = f_read(&fil, dest, expected_bytes, &got);
    (void)f_close(&fil);
    XTime_GetTime(&end);

    if (fr != FR_OK || got != expected_bytes) {
        set_last(FPGA_STATUS_ERROR, fr, path, got, ticks_to_ms(end - start));
        return FPGA_STATUS_ERROR;
    }

    g_sd_state.files_loaded += 1U;
    g_sd_state.bytes_loaded += expected_bytes;
    set_last(FPGA_STATUS_OK, FR_OK, path, got, ticks_to_ms(end - start));
    return FPGA_STATUS_OK;
}

static fpga_status_t read_file_to_buffer(
    const char *name,
    fpga_buffer_t *buffer,
    uint32_t expected_bytes)
{
    fpga_status_t status;
    if (buffer == 0 || buffer->addr == 0 || buffer->bytes < expected_bytes) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    status = read_file_exact(name, buffer->addr, expected_bytes);
    if (status == FPGA_STATUS_OK) {
        fpga_flush_buffer(buffer);
    }
    buffer->bytes = expected_bytes;
    return status;
}

fpga_status_t sd_weight_store_probe_shared(void)
{
    FILINFO info;
    FRESULT fr;
    char path[SD_WEIGHT_MAX_PATH];

    if (mount_once() != FPGA_STATUS_OK) {
        return FPGA_STATUS_ERROR;
    }
    fr = stat_weight_file(SD_WEIGHT_SHARED_FILE, &info, path, sizeof(path));
    if (fr != FR_OK) {
        set_last(FPGA_STATUS_ERROR, fr, path, 0U, 0U);
        return FPGA_STATUS_ERROR;
    }
    if ((uint64_t)info.fsize != (uint64_t)LM_HEAD_WEIGHT_BYTES) {
        set_last(FPGA_STATUS_BAD_REQUEST, FR_OK, path, (uint32_t)info.fsize, 0U);
        return FPGA_STATUS_BAD_REQUEST;
    }
    set_last(FPGA_STATUS_OK, FR_OK, path, (uint32_t)info.fsize, 0U);
    return FPGA_STATUS_OK;
}

fpga_status_t sd_weight_store_read_shared_chunk(
    const fpga_buffer_t *scratch,
    uint32_t offset,
    uint32_t bytes,
    uint32_t write_lm_head)
{
    FIL fil;
    FILINFO info;
    FRESULT fr;
    UINT got = 0U;
    char path[SD_WEIGHT_MAX_PATH];
    XTime start;
    XTime end;

    if (scratch == 0 || scratch->addr == 0 || scratch->bytes == 0U || bytes == 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (bytes > scratch->bytes || bytes > SD_WEIGHT_SHARED_CHUNK_BYTES) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if ((uint64_t)offset + (uint64_t)bytes > (uint64_t)LM_HEAD_WEIGHT_BYTES) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (mount_once() != FPGA_STATUS_OK) {
        return FPGA_STATUS_ERROR;
    }
    fr = stat_weight_file(SD_WEIGHT_SHARED_FILE, &info, path, sizeof(path));
    if (fr != FR_OK) {
        set_last(FPGA_STATUS_ERROR, fr, path, 0U, 0U);
        return FPGA_STATUS_ERROR;
    }
    if ((uint64_t)info.fsize != (uint64_t)LM_HEAD_WEIGHT_BYTES) {
        set_last(FPGA_STATUS_BAD_REQUEST, FR_OK, path, (uint32_t)info.fsize, 0U);
        return FPGA_STATUS_BAD_REQUEST;
    }

    XTime_GetTime(&start);
    fr = f_open(&fil, path, FA_READ);
    if (fr != FR_OK) {
        set_last(FPGA_STATUS_ERROR, fr, path, 0U, 0U);
        return FPGA_STATUS_ERROR;
    }
    fr = f_lseek(&fil, offset);
    if (fr == FR_OK) {
        set_last(FPGA_STATUS_OK, FR_OK, path, offset, 0U);
        fr = f_read(&fil, scratch->addr, bytes, &got);
    }
    (void)f_close(&fil);
    XTime_GetTime(&end);
    if (fr != FR_OK || got != bytes) {
        set_last(FPGA_STATUS_ERROR, fr, path, got, ticks_to_ms(end - start));
        return FPGA_STATUS_ERROR;
    }

    if (write_lm_head != 0U) {
        lm_head_weight_params_t params;
        fpga_buffer_t chunk;

        chunk.addr = scratch->addr;
        chunk.bytes = bytes;
        params.flags = 0U;
        if (offset == 0U) {
            params.flags |= LM_HEAD_FLAG_FIRST_CHUNK;
        }
        if ((uint64_t)offset + (uint64_t)bytes == (uint64_t)LM_HEAD_WEIGHT_BYTES) {
            params.flags |= LM_HEAD_FLAG_LAST_CHUNK;
        }
        params.hidden_size = LM_HEAD_HIDDEN_SIZE;
        params.vocab_size = LM_HEAD_VOCAB_SIZE;
        params.total_bytes = LM_HEAD_WEIGHT_BYTES;
        params.offset = offset;
        if (op_lm_head_load_weight(&chunk, &params) != FPGA_STATUS_OK) {
            set_last(FPGA_STATUS_ERROR, FR_OK, path, bytes, ticks_to_ms(end - start));
            return FPGA_STATUS_ERROR;
        }
        if ((params.flags & LM_HEAD_FLAG_LAST_CHUNK) != 0U) {
            g_sd_state.shared_loaded = 1U;
            g_sd_state.files_loaded += 1U;
            refresh_all_preloaded();
        }
    }

    g_sd_state.bytes_loaded += bytes;
    set_last(FPGA_STATUS_OK, FR_OK, path, offset + bytes, ticks_to_ms(end - start));
    return FPGA_STATUS_OK;
}

static fpga_status_t read_layer_file(
    uint32_t layer_id,
    const char *suffix,
    fpga_buffer_t *buffer,
    uint32_t expected_bytes)
{
    char name[96];
    if (layer_id >= SD_WEIGHT_NUM_LAYERS) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    (void)snprintf(name, sizeof(name), "layer%02lu.%s", (unsigned long)layer_id, suffix);
    return read_file_to_buffer(name, buffer, expected_bytes);
}

static fpga_status_t read_named_file_to_addr(
    const char *name,
    uint64_t addr,
    uint32_t expected_bytes,
    const fpga_buffer_t *scratch)
{
    FIL fil;
    FILINFO info;
    FRESULT fr;
    UINT got = 0U;
    char path[SD_WEIGHT_MAX_PATH];
    uint8_t *scratch_addr;
    uint8_t *dest_addr;
    uint32_t chunk_capacity;
    uint64_t offset = 0ULL;
    XTime start;
    XTime end;
    fpga_buffer_t buffer = buffer_at(addr, expected_bytes);

    if (scratch == 0 || scratch->addr == 0 || scratch->bytes == 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (fpga_model_memory_map_validate() != FPGA_STATUS_OK ||
        fpga_model_memory_map_range_in_model_ddr(addr, expected_bytes) == 0U) {
        return FPGA_STATUS_ERROR;
    }
    if (mount_once() != FPGA_STATUS_OK) {
        return FPGA_STATUS_ERROR;
    }
    fr = stat_weight_file(name, &info, path, sizeof(path));
    if (fr != FR_OK) {
        set_last(FPGA_STATUS_ERROR, fr, path, 0U, 0U);
        return FPGA_STATUS_ERROR;
    }
    if ((uint64_t)info.fsize != (uint64_t)expected_bytes) {
        set_last(FPGA_STATUS_BAD_REQUEST, FR_OK, path, (uint32_t)info.fsize, 0U);
        return FPGA_STATUS_BAD_REQUEST;
    }

    chunk_capacity = scratch->bytes > SD_WEIGHT_SHARED_CHUNK_BYTES ?
        SD_WEIGHT_SHARED_CHUNK_BYTES : (uint32_t)scratch->bytes;
    scratch_addr = (uint8_t *)scratch->addr;
    dest_addr = (uint8_t *)buffer.addr;

    XTime_GetTime(&start);
    fr = f_open(&fil, path, FA_READ);
    if (fr != FR_OK) {
        set_last(FPGA_STATUS_ERROR, fr, path, 0U, 0U);
        return FPGA_STATUS_ERROR;
    }

    while (offset < (uint64_t)expected_bytes) {
        const uint32_t remaining = (uint32_t)((uint64_t)expected_bytes - offset);
        const uint32_t chunk_bytes = remaining > chunk_capacity ? chunk_capacity : remaining;
        set_last(FPGA_STATUS_OK, FR_OK, path, (uint32_t)offset, 0U);
        fr = f_read(&fil, scratch_addr, chunk_bytes, &got);
        if (fr != FR_OK || got != chunk_bytes) {
            (void)f_close(&fil);
            XTime_GetTime(&end);
            set_last(FPGA_STATUS_ERROR, fr, path, got, ticks_to_ms(end - start));
            return FPGA_STATUS_ERROR;
        }
        memcpy(dest_addr + offset, scratch_addr, chunk_bytes);
        offset += chunk_bytes;
    }
    (void)f_close(&fil);
    XTime_GetTime(&end);

    g_sd_state.files_loaded += 1U;
    g_sd_state.bytes_loaded += expected_bytes;
    set_last(FPGA_STATUS_OK, FR_OK, path, expected_bytes, ticks_to_ms(end - start));
    fpga_flush_buffer(&buffer);
    return FPGA_STATUS_OK;
}

static fpga_status_t read_layer_file_to_addr(
    uint32_t layer_id,
    const char *suffix,
    uint64_t addr,
    uint32_t expected_bytes,
    const fpga_buffer_t *scratch)
{
    char name[96];
    if (layer_id >= SD_WEIGHT_NUM_LAYERS) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    (void)snprintf(name, sizeof(name), "layer%02lu.%s", (unsigned long)layer_id, suffix);
    return read_named_file_to_addr(name, addr, expected_bytes, scratch);
}

fpga_status_t sd_weight_store_preload_layer(uint32_t layer_id, const fpga_buffer_t *scratch)
{
    fpga_status_t status;

    if (scratch == 0 || scratch->addr == 0 || scratch->bytes == 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (layer_is_preloaded(layer_id) != 0U) {
        return FPGA_STATUS_OK;
    }

    status = read_layer_file_to_addr(layer_id, "qkv.wq.bf16.bin",
                                     layer_addr(layer_id, SD_WEIGHT_OFF_QKV_WQ), SD_WEIGHT_Q_BYTES, scratch);
    if (status != FPGA_STATUS_OK) { return status; }
    status = read_layer_file_to_addr(layer_id, "qkv.wk.bf16.bin",
                                     layer_addr(layer_id, SD_WEIGHT_OFF_QKV_WK), SD_WEIGHT_KV_BYTES, scratch);
    if (status != FPGA_STATUS_OK) { return status; }
    status = read_layer_file_to_addr(layer_id, "qkv.wv.bf16.bin",
                                     layer_addr(layer_id, SD_WEIGHT_OFF_QKV_WV), SD_WEIGHT_KV_BYTES, scratch);
    if (status != FPGA_STATUS_OK) { return status; }
    status = read_layer_file_to_addr(layer_id, "qkv.bq.bf16.bin",
                                     layer_addr(layer_id, SD_WEIGHT_OFF_QKV_BQ), SD_WEIGHT_Q_BIAS_BYTES, scratch);
    if (status != FPGA_STATUS_OK) { return status; }
    status = read_layer_file_to_addr(layer_id, "qkv.bk.bf16.bin",
                                     layer_addr(layer_id, SD_WEIGHT_OFF_QKV_BK), SD_WEIGHT_KV_BIAS_BYTES, scratch);
    if (status != FPGA_STATUS_OK) { return status; }
    status = read_layer_file_to_addr(layer_id, "qkv.bv.bf16.bin",
                                     layer_addr(layer_id, SD_WEIGHT_OFF_QKV_BV), SD_WEIGHT_KV_BIAS_BYTES, scratch);
    if (status != FPGA_STATUS_OK) { return status; }
    status = read_layer_file_to_addr(layer_id, "attn_out.weight.bf16.bin",
                                     layer_addr(layer_id, SD_WEIGHT_OFF_ATTN_OUT), SD_WEIGHT_Q_BYTES, scratch);
    if (status != FPGA_STATUS_OK) { return status; }
    status = read_layer_file_to_addr(layer_id, "mlp.gate.fp16.bin",
                                     layer_addr(layer_id, SD_WEIGHT_OFF_MLP_GATE), SD_WEIGHT_SWIGLU_ONE_BYTES, scratch);
    if (status != FPGA_STATUS_OK) { return status; }
    status = read_layer_file_to_addr(layer_id, "mlp.up.fp16.bin",
                                     layer_addr(layer_id, SD_WEIGHT_OFF_MLP_UP), SD_WEIGHT_SWIGLU_ONE_BYTES, scratch);
    if (status != FPGA_STATUS_OK) { return status; }
    status = read_layer_file_to_addr(layer_id, "mlp.down.fp16.bin",
                                     layer_addr(layer_id, SD_WEIGHT_OFF_MLP_DOWN), SD_WEIGHT_SWIGLU_ONE_BYTES, scratch);
    if (status != FPGA_STATUS_OK) { return status; }
    status = read_layer_file_to_addr(layer_id, "input_layernorm.weight.bf16.bin",
                                     layer_addr(layer_id, SD_WEIGHT_OFF_RMS_IN), SD_WEIGHT_RMS_BYTES, scratch);
    if (status != FPGA_STATUS_OK) { return status; }
    status = read_layer_file_to_addr(layer_id, "post_attention_layernorm.weight.bf16.bin",
                                     layer_addr(layer_id, SD_WEIGHT_OFF_RMS_POST), SD_WEIGHT_RMS_BYTES, scratch);
    if (status != FPGA_STATUS_OK) { return status; }

    g_sd_state.layer_preloaded_mask |= (1UL << layer_id);
    refresh_all_preloaded();
    return FPGA_STATUS_OK;
}

fpga_status_t sd_weight_store_preload_final(const fpga_buffer_t *scratch)
{
    fpga_status_t status;

    if (scratch == 0 || scratch->addr == 0 || scratch->bytes == 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (g_sd_state.final_norm_preloaded != 0U) {
        return FPGA_STATUS_OK;
    }
    status = read_named_file_to_addr(
        "final_norm.weight.bf16.bin",
        SD_WEIGHT_FINAL_NORM_ADDR,
        SD_WEIGHT_RMS_BYTES,
        scratch);
    if (status != FPGA_STATUS_OK) {
        return status;
    }
    g_sd_state.final_norm_preloaded = 1U;
    refresh_all_preloaded();
    return FPGA_STATUS_OK;
}

fpga_status_t sd_weight_store_preload_rope(const fpga_buffer_t *scratch)
{
    fpga_status_t status;

    if (scratch == 0 || scratch->addr == 0 || scratch->bytes == 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (g_sd_state.rope_loaded != 0U) {
        return FPGA_STATUS_OK;
    }
    status = read_named_file_to_addr(
        SD_WEIGHT_ROPE_COS_FILE,
        SD_WEIGHT_ROPE_COS_ADDR,
        SD_WEIGHT_ROPE_TABLE_BYTES,
        scratch);
    if (status != FPGA_STATUS_OK) {
        return status;
    }
    status = read_named_file_to_addr(
        SD_WEIGHT_ROPE_SIN_FILE,
        SD_WEIGHT_ROPE_SIN_ADDR,
        SD_WEIGHT_ROPE_TABLE_BYTES,
        scratch);
    if (status != FPGA_STATUS_OK) {
        return status;
    }
    g_sd_state.rope_loaded = 1U;
    refresh_all_preloaded();
    return FPGA_STATUS_OK;
}

fpga_status_t sd_weight_store_clear_cache(void)
{
    g_sd_state.shared_loaded = 0U;
    g_sd_state.all_preloaded = 0U;
    g_sd_state.final_norm_preloaded = 0U;
    g_sd_state.rope_loaded = 0U;
    g_sd_state.layer_preloaded_mask = 0U;
    g_sd_state.files_loaded = 0U;
    g_sd_state.bytes_loaded = 0ULL;
    g_sd_state.preload_files = 0U;
    g_sd_state.preload_bytes = 0ULL;
    g_sd_state.preload_ms = 0U;
    set_last(FPGA_STATUS_OK, FR_OK, "cache-cleared", 0U, 0U);
    return FPGA_STATUS_OK;
}

fpga_status_t sd_weight_store_load_shared(const fpga_buffer_t *scratch)
{
    FIL fil;
    FILINFO info;
    FRESULT fr;
    UINT got = 0U;
    char path[SD_WEIGHT_MAX_PATH];
    uint8_t *scratch_addr;
    uint32_t chunk_capacity;
    uint64_t offset = 0ULL;
    XTime start;
    XTime end;
    lm_head_weight_params_t params;
    fpga_buffer_t chunk;

    if (scratch == 0 || scratch->addr == 0 || scratch->bytes == 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (fpga_model_memory_map_validate() != FPGA_STATUS_OK) {
        return FPGA_STATUS_ERROR;
    }
    if (mount_once() != FPGA_STATUS_OK) {
        return FPGA_STATUS_ERROR;
    }
    if (g_sd_state.shared_loaded != 0U) {
        return FPGA_STATUS_OK;
    }
    fr = stat_weight_file(SD_WEIGHT_SHARED_FILE, &info, path, sizeof(path));
    if (fr != FR_OK) {
        set_last(FPGA_STATUS_ERROR, fr, path, 0U, 0U);
        return FPGA_STATUS_ERROR;
    }
    if ((uint64_t)info.fsize != (uint64_t)LM_HEAD_WEIGHT_BYTES) {
        set_last(FPGA_STATUS_BAD_REQUEST, FR_OK, path, (uint32_t)info.fsize, 0U);
        return FPGA_STATUS_BAD_REQUEST;
    }

    chunk_capacity = scratch->bytes > SD_WEIGHT_SHARED_CHUNK_BYTES ?
        SD_WEIGHT_SHARED_CHUNK_BYTES : (uint32_t)scratch->bytes;
    scratch_addr = (uint8_t *)scratch->addr;

    XTime_GetTime(&start);
    fr = f_open(&fil, path, FA_READ);
    if (fr != FR_OK) {
        set_last(FPGA_STATUS_ERROR, fr, path, 0U, 0U);
        return FPGA_STATUS_ERROR;
    }

    while (offset < (uint64_t)LM_HEAD_WEIGHT_BYTES) {
        const uint32_t remaining = (uint32_t)((uint64_t)LM_HEAD_WEIGHT_BYTES - offset);
        const uint32_t chunk_bytes = remaining > chunk_capacity ? chunk_capacity : remaining;
        set_last(FPGA_STATUS_OK, FR_OK, path, (uint32_t)offset, 0U);
        fr = f_read(&fil, scratch_addr, chunk_bytes, &got);
        if (fr != FR_OK || got != chunk_bytes) {
            (void)f_close(&fil);
            XTime_GetTime(&end);
            set_last(FPGA_STATUS_ERROR, fr, path, got, ticks_to_ms(end - start));
            return FPGA_STATUS_ERROR;
        }

        chunk.addr = scratch_addr;
        chunk.bytes = chunk_bytes;
        params.flags = 0U;
        if (offset == 0ULL) {
            params.flags |= LM_HEAD_FLAG_FIRST_CHUNK;
        }
        if (offset + chunk_bytes == (uint64_t)LM_HEAD_WEIGHT_BYTES) {
            params.flags |= LM_HEAD_FLAG_LAST_CHUNK;
        }
        params.hidden_size = LM_HEAD_HIDDEN_SIZE;
        params.vocab_size = LM_HEAD_VOCAB_SIZE;
        params.total_bytes = LM_HEAD_WEIGHT_BYTES;
        params.offset = offset;
        if (op_lm_head_load_weight(&chunk, &params) != FPGA_STATUS_OK) {
            (void)f_close(&fil);
            XTime_GetTime(&end);
            set_last(FPGA_STATUS_ERROR, FR_OK, path, chunk_bytes, ticks_to_ms(end - start));
            return FPGA_STATUS_ERROR;
        }
        offset += chunk_bytes;
    }
    (void)f_close(&fil);
    XTime_GetTime(&end);

    g_sd_state.shared_loaded = 1U;
    refresh_all_preloaded();
    g_sd_state.files_loaded += 1U;
    g_sd_state.bytes_loaded += LM_HEAD_WEIGHT_BYTES;
    set_last(FPGA_STATUS_OK, FR_OK, path, LM_HEAD_WEIGHT_BYTES, ticks_to_ms(end - start));
    return FPGA_STATUS_OK;
}

fpga_status_t sd_weight_store_preload_all(const fpga_buffer_t *scratch)
{
    uint32_t layer_id;
    fpga_status_t status;
    XTime start;
    XTime end;
    const uint32_t files_before = g_sd_state.files_loaded;
    const uint64_t bytes_before = g_sd_state.bytes_loaded;

    if (g_sd_state.all_preloaded != 0U) {
        return FPGA_STATUS_OK;
    }
    XTime_GetTime(&start);
    status = sd_weight_store_load_shared(scratch);
    if (status != FPGA_STATUS_OK) {
        return status;
    }
    for (layer_id = 0U; layer_id < SD_WEIGHT_NUM_LAYERS; ++layer_id) {
        status = sd_weight_store_preload_layer(layer_id, scratch);
        if (status != FPGA_STATUS_OK) {
            return status;
        }
    }
    status = sd_weight_store_preload_final(scratch);
    if (status != FPGA_STATUS_OK) {
        return status;
    }
    status = sd_weight_store_preload_rope(scratch);
    if (status != FPGA_STATUS_OK) {
        return status;
    }

    XTime_GetTime(&end);
    refresh_all_preloaded();
    g_sd_state.preload_files = g_sd_state.files_loaded - files_before;
    g_sd_state.preload_bytes = g_sd_state.bytes_loaded - bytes_before;
    g_sd_state.preload_ms = ticks_to_ms(end - start);
    set_last(
        g_sd_state.all_preloaded != 0U ? FPGA_STATUS_OK : FPGA_STATUS_ERROR,
        FR_OK,
        "preload-all",
        g_sd_state.preload_files,
        g_sd_state.preload_ms);
    return g_sd_state.all_preloaded != 0U ? FPGA_STATUS_OK : FPGA_STATUS_ERROR;
}

fpga_status_t sd_weight_store_get_rope_slice(
    uint32_t start_pos,
    uint32_t token_count,
    fpga_buffer_t *dest)
{
    const uint32_t row_bytes = SD_WEIGHT_ROPE_HEAD_DIM * SD_WEIGHT_BF16_BYTES;
    uint32_t slice_bytes;
    uint32_t source_offset;
    uint8_t *out;

    if (dest == 0 || dest->addr == 0 || token_count == 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (g_sd_state.rope_loaded == 0U) {
        set_last(FPGA_STATUS_ERROR, FR_OK, "rope-not-loaded", 0U, 0U);
        return FPGA_STATUS_ERROR;
    }
    if (start_pos >= SD_WEIGHT_ROPE_MAX_SEQ_LEN ||
        token_count > SD_WEIGHT_ROPE_MAX_SEQ_LEN ||
        start_pos + token_count > SD_WEIGHT_ROPE_MAX_SEQ_LEN) {
        set_last(FPGA_STATUS_BAD_REQUEST, FR_OK, "rope-range", start_pos + token_count, 0U);
        return FPGA_STATUS_BAD_REQUEST;
    }

    slice_bytes = token_count * row_bytes;
    if (dest->bytes < (2U * slice_bytes)) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    source_offset = start_pos * row_bytes;
    out = (uint8_t *)dest->addr;
    memcpy(out, (const uint8_t *)addr_to_ptr(SD_WEIGHT_ROPE_COS_ADDR) + source_offset, slice_bytes);
    memcpy(out + slice_bytes, (const uint8_t *)addr_to_ptr(SD_WEIGHT_ROPE_SIN_ADDR) + source_offset, slice_bytes);
    dest->bytes = 2U * slice_bytes;
    fpga_flush_buffer(dest);
    return FPGA_STATUS_OK;
}

fpga_status_t sd_weight_store_load_rms(
    uint32_t layer_id,
    uint32_t weight_kind,
    fpga_buffer_t *dest)
{
    fpga_buffer_t buffer;
    if (dest == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (weight_kind == FPGA_SD_WEIGHT_KIND_RMS_FINAL &&
        g_sd_state.final_norm_preloaded != 0U) {
        dest->addr = addr_to_ptr(SD_WEIGHT_FINAL_NORM_ADDR);
        dest->bytes = SD_WEIGHT_RMS_BYTES;
        return FPGA_STATUS_OK;
    }
    if (layer_is_preloaded(layer_id) != 0U) {
        if (weight_kind == FPGA_SD_WEIGHT_KIND_RMS_INPUT) {
            dest->addr = addr_to_ptr(layer_addr(layer_id, SD_WEIGHT_OFF_RMS_IN));
            dest->bytes = SD_WEIGHT_RMS_BYTES;
            return FPGA_STATUS_OK;
        }
        if (weight_kind == FPGA_SD_WEIGHT_KIND_RMS_POST) {
            dest->addr = addr_to_ptr(layer_addr(layer_id, SD_WEIGHT_OFF_RMS_POST));
            dest->bytes = SD_WEIGHT_RMS_BYTES;
            return FPGA_STATUS_OK;
        }
    }
    buffer = *dest;
    if (weight_kind == FPGA_SD_WEIGHT_KIND_RMS_INPUT) {
        return read_layer_file(layer_id, "input_layernorm.weight.bf16.bin", &buffer, SD_WEIGHT_RMS_BYTES);
    }
    if (weight_kind == FPGA_SD_WEIGHT_KIND_RMS_POST) {
        return read_layer_file(layer_id, "post_attention_layernorm.weight.bf16.bin", &buffer, SD_WEIGHT_RMS_BYTES);
    }
    if (weight_kind == FPGA_SD_WEIGHT_KIND_RMS_FINAL) {
        return read_file_to_buffer("final_norm.weight.bf16.bin", &buffer, SD_WEIGHT_RMS_BYTES);
    }
    return FPGA_STATUS_BAD_REQUEST;
}

fpga_status_t sd_weight_store_load_qkv(
    uint32_t layer_id,
    const fpga_buffer_t *weight_pool,
    sd_weight_qkv_buffers_t *buffers)
{
    fpga_buffer_t segment;
    uint8_t *cursor;
    fpga_status_t status;
    const uint32_t total =
        SD_WEIGHT_Q_BYTES + SD_WEIGHT_KV_BYTES + SD_WEIGHT_KV_BYTES +
        SD_WEIGHT_Q_BIAS_BYTES + SD_WEIGHT_KV_BIAS_BYTES + SD_WEIGHT_KV_BIAS_BYTES;

    if (weight_pool == 0 || weight_pool->addr == 0 || buffers == 0 ||
        weight_pool->bytes < total || layer_id >= SD_WEIGHT_NUM_LAYERS) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (layer_is_preloaded(layer_id) != 0U) {
        buffers->wq = buffer_at(layer_addr(layer_id, SD_WEIGHT_OFF_QKV_WQ), SD_WEIGHT_Q_BYTES);
        buffers->wk = buffer_at(layer_addr(layer_id, SD_WEIGHT_OFF_QKV_WK), SD_WEIGHT_KV_BYTES);
        buffers->wv = buffer_at(layer_addr(layer_id, SD_WEIGHT_OFF_QKV_WV), SD_WEIGHT_KV_BYTES);
        buffers->bq = buffer_at(layer_addr(layer_id, SD_WEIGHT_OFF_QKV_BQ), SD_WEIGHT_Q_BIAS_BYTES);
        buffers->bk = buffer_at(layer_addr(layer_id, SD_WEIGHT_OFF_QKV_BK), SD_WEIGHT_KV_BIAS_BYTES);
        buffers->bv = buffer_at(layer_addr(layer_id, SD_WEIGHT_OFF_QKV_BV), SD_WEIGHT_KV_BIAS_BYTES);
        return FPGA_STATUS_OK;
    }

    cursor = (uint8_t *)weight_pool->addr;
    segment.addr = cursor;
    segment.bytes = SD_WEIGHT_Q_BYTES;
    status = read_layer_file(layer_id, "qkv.wq.bf16.bin", &segment, SD_WEIGHT_Q_BYTES);
    if (status != FPGA_STATUS_OK) {
        return status;
    }
    buffers->wq = segment;
    cursor += SD_WEIGHT_Q_BYTES;

    segment.addr = cursor;
    segment.bytes = SD_WEIGHT_KV_BYTES;
    status = read_layer_file(layer_id, "qkv.wk.bf16.bin", &segment, SD_WEIGHT_KV_BYTES);
    if (status != FPGA_STATUS_OK) {
        return status;
    }
    buffers->wk = segment;
    cursor += SD_WEIGHT_KV_BYTES;

    segment.addr = cursor;
    segment.bytes = SD_WEIGHT_KV_BYTES;
    status = read_layer_file(layer_id, "qkv.wv.bf16.bin", &segment, SD_WEIGHT_KV_BYTES);
    if (status != FPGA_STATUS_OK) {
        return status;
    }
    buffers->wv = segment;
    cursor += SD_WEIGHT_KV_BYTES;

    segment.addr = cursor;
    segment.bytes = SD_WEIGHT_Q_BIAS_BYTES;
    status = read_layer_file(layer_id, "qkv.bq.bf16.bin", &segment, SD_WEIGHT_Q_BIAS_BYTES);
    if (status != FPGA_STATUS_OK) {
        return status;
    }
    buffers->bq = segment;
    cursor += SD_WEIGHT_Q_BIAS_BYTES;

    segment.addr = cursor;
    segment.bytes = SD_WEIGHT_KV_BIAS_BYTES;
    status = read_layer_file(layer_id, "qkv.bk.bf16.bin", &segment, SD_WEIGHT_KV_BIAS_BYTES);
    if (status != FPGA_STATUS_OK) {
        return status;
    }
    buffers->bk = segment;
    cursor += SD_WEIGHT_KV_BIAS_BYTES;

    segment.addr = cursor;
    segment.bytes = SD_WEIGHT_KV_BIAS_BYTES;
    status = read_layer_file(layer_id, "qkv.bv.bf16.bin", &segment, SD_WEIGHT_KV_BIAS_BYTES);
    if (status != FPGA_STATUS_OK) {
        return status;
    }
    buffers->bv = segment;
    return FPGA_STATUS_OK;
}

fpga_status_t sd_weight_store_load_attention_out(
    uint32_t layer_id,
    fpga_buffer_t *dest)
{
    fpga_buffer_t buffer;
    if (dest == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (layer_is_preloaded(layer_id) != 0U) {
        dest->addr = addr_to_ptr(layer_addr(layer_id, SD_WEIGHT_OFF_ATTN_OUT));
        dest->bytes = SD_WEIGHT_Q_BYTES;
        return FPGA_STATUS_OK;
    }
    buffer = *dest;
    return read_layer_file(layer_id, "attn_out.weight.bf16.bin", &buffer, SD_WEIGHT_Q_BYTES);
}

fpga_status_t sd_weight_store_load_swiglu(
    uint32_t layer_id,
    const fpga_buffer_t *weight_pool,
    sd_weight_swiglu_buffers_t *buffers)
{
    fpga_buffer_t segment;
    uint8_t *cursor;
    fpga_status_t status;
    const uint32_t total =
        SD_WEIGHT_SWIGLU_ONE_BYTES + SD_WEIGHT_SWIGLU_ONE_BYTES + SD_WEIGHT_SWIGLU_ONE_BYTES;

    if (weight_pool == 0 || weight_pool->addr == 0 || buffers == 0 ||
        weight_pool->bytes < total || layer_id >= SD_WEIGHT_NUM_LAYERS) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (layer_is_preloaded(layer_id) != 0U) {
        buffers->gate = buffer_at(layer_addr(layer_id, SD_WEIGHT_OFF_MLP_GATE), SD_WEIGHT_SWIGLU_ONE_BYTES);
        buffers->up = buffer_at(layer_addr(layer_id, SD_WEIGHT_OFF_MLP_UP), SD_WEIGHT_SWIGLU_ONE_BYTES);
        buffers->down = buffer_at(layer_addr(layer_id, SD_WEIGHT_OFF_MLP_DOWN), SD_WEIGHT_SWIGLU_ONE_BYTES);
        return FPGA_STATUS_OK;
    }

    cursor = (uint8_t *)weight_pool->addr;
    segment.addr = cursor;
    segment.bytes = SD_WEIGHT_SWIGLU_ONE_BYTES;
    status = read_layer_file(layer_id, "mlp.gate.fp16.bin", &segment, SD_WEIGHT_SWIGLU_ONE_BYTES);
    if (status != FPGA_STATUS_OK) {
        return status;
    }
    buffers->gate = segment;
    cursor += SD_WEIGHT_SWIGLU_ONE_BYTES;

    segment.addr = cursor;
    segment.bytes = SD_WEIGHT_SWIGLU_ONE_BYTES;
    status = read_layer_file(layer_id, "mlp.up.fp16.bin", &segment, SD_WEIGHT_SWIGLU_ONE_BYTES);
    if (status != FPGA_STATUS_OK) {
        return status;
    }
    buffers->up = segment;
    cursor += SD_WEIGHT_SWIGLU_ONE_BYTES;

    segment.addr = cursor;
    segment.bytes = SD_WEIGHT_SWIGLU_ONE_BYTES;
    status = read_layer_file(layer_id, "mlp.down.fp16.bin", &segment, SD_WEIGHT_SWIGLU_ONE_BYTES);
    if (status != FPGA_STATUS_OK) {
        return status;
    }
    buffers->down = segment;
    return FPGA_STATUS_OK;
}

#else

fpga_status_t sd_weight_store_clear_cache(void)
{
    g_sd_state.last_status = FPGA_STATUS_UNSUPPORTED;
    return FPGA_STATUS_UNSUPPORTED;
}

fpga_status_t sd_weight_store_load_shared(const fpga_buffer_t *scratch)
{
    (void)scratch;
    g_sd_state.last_status = FPGA_STATUS_UNSUPPORTED;
    return FPGA_STATUS_UNSUPPORTED;
}

fpga_status_t sd_weight_store_probe_shared(void)
{
    g_sd_state.last_status = FPGA_STATUS_UNSUPPORTED;
    return FPGA_STATUS_UNSUPPORTED;
}

fpga_status_t sd_weight_store_read_shared_chunk(
    const fpga_buffer_t *scratch,
    uint32_t offset,
    uint32_t bytes,
    uint32_t write_lm_head)
{
    (void)scratch;
    (void)offset;
    (void)bytes;
    (void)write_lm_head;
    g_sd_state.last_status = FPGA_STATUS_UNSUPPORTED;
    return FPGA_STATUS_UNSUPPORTED;
}

fpga_status_t sd_weight_store_preload_layer(uint32_t layer_id, const fpga_buffer_t *scratch)
{
    (void)layer_id;
    (void)scratch;
    return FPGA_STATUS_UNSUPPORTED;
}

fpga_status_t sd_weight_store_preload_final(const fpga_buffer_t *scratch)
{
    (void)scratch;
    return FPGA_STATUS_UNSUPPORTED;
}

fpga_status_t sd_weight_store_preload_rope(const fpga_buffer_t *scratch)
{
    (void)scratch;
    return FPGA_STATUS_UNSUPPORTED;
}

fpga_status_t sd_weight_store_preload_all(const fpga_buffer_t *scratch)
{
    (void)scratch;
    g_sd_state.last_status = FPGA_STATUS_UNSUPPORTED;
    return FPGA_STATUS_UNSUPPORTED;
}

fpga_status_t sd_weight_store_get_rope_slice(
    uint32_t start_pos,
    uint32_t token_count,
    fpga_buffer_t *dest)
{
    (void)start_pos;
    (void)token_count;
    (void)dest;
    g_sd_state.last_status = FPGA_STATUS_UNSUPPORTED;
    return FPGA_STATUS_UNSUPPORTED;
}

fpga_status_t sd_weight_store_load_rms(
    uint32_t layer_id,
    uint32_t weight_kind,
    fpga_buffer_t *dest)
{
    (void)layer_id;
    (void)weight_kind;
    (void)dest;
    g_sd_state.last_status = FPGA_STATUS_UNSUPPORTED;
    return FPGA_STATUS_UNSUPPORTED;
}

fpga_status_t sd_weight_store_load_qkv(
    uint32_t layer_id,
    const fpga_buffer_t *weight_pool,
    sd_weight_qkv_buffers_t *buffers)
{
    (void)layer_id;
    (void)weight_pool;
    (void)buffers;
    g_sd_state.last_status = FPGA_STATUS_UNSUPPORTED;
    return FPGA_STATUS_UNSUPPORTED;
}

fpga_status_t sd_weight_store_load_attention_out(
    uint32_t layer_id,
    fpga_buffer_t *dest)
{
    (void)layer_id;
    (void)dest;
    g_sd_state.last_status = FPGA_STATUS_UNSUPPORTED;
    return FPGA_STATUS_UNSUPPORTED;
}

fpga_status_t sd_weight_store_load_swiglu(
    uint32_t layer_id,
    const fpga_buffer_t *weight_pool,
    sd_weight_swiglu_buffers_t *buffers)
{
    (void)layer_id;
    (void)weight_pool;
    (void)buffers;
    g_sd_state.last_status = FPGA_STATUS_UNSUPPORTED;
    return FPGA_STATUS_UNSUPPORTED;
}

#endif

uint32_t sd_weight_store_model_ready(void)
{
    return g_sd_state.all_preloaded != 0U ? 1U : 0U;
}

fpga_status_t sd_weight_store_status_json(
    char *out,
    uint32_t capacity,
    uint32_t *bytes_written)
{
    int n;
    if (out == 0 || bytes_written == 0 || capacity == 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    n = snprintf(
        out,
        capacity,
        "{\"have_xilffs\":%lu,\"mounted\":%lu,\"shared_loaded\":%lu,"
        "\"all_preloaded\":%lu,\"final_norm_preloaded\":%lu,"
        "\"rope_loaded\":%lu,\"rope_max_seq_len\":%lu,"
        "\"rope_table_bytes_each\":%lu,"
        "\"layer_preloaded_mask\":\"0x%06lx\","
        "\"drive\":\"%s\",\"base_dir\":\"%s\",\"files_loaded\":%lu,"
        "\"bytes_loaded\":%llu,\"preload_files\":%lu,"
        "\"preload_bytes\":%llu,\"preload_ms\":%lu,"
        "\"last_status\":%lu,\"last_fr\":%lu,"
        "\"last_path\":\"%s\",\"last_bytes\":%lu,\"last_ms\":%lu}",
        (unsigned long)g_sd_state.have_xilffs,
        (unsigned long)g_sd_state.mounted,
        (unsigned long)g_sd_state.shared_loaded,
        (unsigned long)g_sd_state.all_preloaded,
        (unsigned long)g_sd_state.final_norm_preloaded,
        (unsigned long)g_sd_state.rope_loaded,
        (unsigned long)SD_WEIGHT_ROPE_MAX_SEQ_LEN,
        (unsigned long)SD_WEIGHT_ROPE_TABLE_BYTES,
        (unsigned long)g_sd_state.layer_preloaded_mask,
        g_sd_state.drive,
        g_sd_state.base_dir,
        (unsigned long)g_sd_state.files_loaded,
        (unsigned long long)g_sd_state.bytes_loaded,
        (unsigned long)g_sd_state.preload_files,
        (unsigned long long)g_sd_state.preload_bytes,
        (unsigned long)g_sd_state.preload_ms,
        (unsigned long)g_sd_state.last_status,
        (unsigned long)g_sd_state.last_fr,
        g_sd_state.last_path,
        (unsigned long)g_sd_state.last_bytes,
        (unsigned long)g_sd_state.last_ms);
    if (n < 0 || (uint32_t)n >= capacity) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    *bytes_written = (uint32_t)n;
    return FPGA_STATUS_OK;
}
