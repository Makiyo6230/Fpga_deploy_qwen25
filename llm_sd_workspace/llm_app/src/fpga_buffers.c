#include "fpga_buffers.h"

#include <string.h>

#include "fpga_platform_config.h"

#if defined(__GNUC__)
#define FPGA_ALIGNED(bytes) __attribute__((aligned(bytes)))
#else
#define FPGA_ALIGNED(bytes)
#endif

#ifdef XILINX_STANDALONE
#include "xil_cache.h"
#endif

static uint8_t activation_a_storage[FPGA_ACTIVATION_BYTES] FPGA_ALIGNED(FPGA_BUFFER_ALIGNMENT);
static uint8_t activation_b_storage[FPGA_ACTIVATION_BYTES] FPGA_ALIGNED(FPGA_BUFFER_ALIGNMENT);
static uint8_t workspace_storage[FPGA_WORKSPACE_BYTES] FPGA_ALIGNED(FPGA_BUFFER_ALIGNMENT);
static uint8_t weights_storage[FPGA_WEIGHT_BYTES] FPGA_ALIGNED(FPGA_BUFFER_ALIGNMENT);
static uint8_t output_storage[FPGA_ACTIVATION_BYTES] FPGA_ALIGNED(FPGA_BUFFER_ALIGNMENT);
static uint8_t hidden_a_storage[FPGA_ACTIVATION_BYTES] FPGA_ALIGNED(FPGA_BUFFER_ALIGNMENT);
static uint8_t hidden_b_storage[FPGA_ACTIVATION_BYTES] FPGA_ALIGNED(FPGA_BUFFER_ALIGNMENT);
static uint8_t kv_shadow_k_storage[FPGA_QWEN_LAYER_KV_SHADOW_BYTES] FPGA_ALIGNED(FPGA_BUFFER_ALIGNMENT);
static uint8_t kv_shadow_v_storage[FPGA_QWEN_LAYER_KV_SHADOW_BYTES] FPGA_ALIGNED(FPGA_BUFFER_ALIGNMENT);

fpga_status_t fpga_buffers_init(fpga_buffer_pool_t *pool)
{
    if (pool == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    memset(activation_a_storage, 0, sizeof(activation_a_storage));
    memset(activation_b_storage, 0, sizeof(activation_b_storage));
    memset(workspace_storage, 0, sizeof(workspace_storage));
    memset(weights_storage, 0, sizeof(weights_storage));
    memset(output_storage, 0, sizeof(output_storage));
    memset(hidden_a_storage, 0, sizeof(hidden_a_storage));
    memset(hidden_b_storage, 0, sizeof(hidden_b_storage));
    memset(kv_shadow_k_storage, 0, sizeof(kv_shadow_k_storage));
    memset(kv_shadow_v_storage, 0, sizeof(kv_shadow_v_storage));

    pool->activation_a.addr = activation_a_storage;
    pool->activation_a.bytes = sizeof(activation_a_storage);
    pool->activation_b.addr = activation_b_storage;
    pool->activation_b.bytes = sizeof(activation_b_storage);
    pool->workspace.addr = workspace_storage;
    pool->workspace.bytes = sizeof(workspace_storage);
    pool->weights.addr = weights_storage;
    pool->weights.bytes = sizeof(weights_storage);
    pool->output.addr = output_storage;
    pool->output.bytes = sizeof(output_storage);
    pool->hidden_a.addr = hidden_a_storage;
    pool->hidden_a.bytes = sizeof(hidden_a_storage);
    pool->hidden_b.addr = hidden_b_storage;
    pool->hidden_b.bytes = sizeof(hidden_b_storage);
    pool->kv_shadow_k.addr = kv_shadow_k_storage;
    pool->kv_shadow_k.bytes = sizeof(kv_shadow_k_storage);
    pool->kv_shadow_v.addr = kv_shadow_v_storage;
    pool->kv_shadow_v.bytes = sizeof(kv_shadow_v_storage);
    return FPGA_STATUS_OK;
}

void fpga_flush_buffer(const fpga_buffer_t *buffer)
{
#ifdef XILINX_STANDALONE
    if (buffer != 0 && buffer->addr != 0 && buffer->bytes != 0U) {
        Xil_DCacheFlushRange((INTPTR)buffer->addr, (u32)buffer->bytes);
    }
#else
    (void)buffer;
#endif
}

void fpga_invalidate_buffer(const fpga_buffer_t *buffer)
{
#ifdef XILINX_STANDALONE
    if (buffer != 0 && buffer->addr != 0 && buffer->bytes != 0U) {
        Xil_DCacheInvalidateRange((INTPTR)buffer->addr, (u32)buffer->bytes);
    }
#else
    (void)buffer;
#endif
}
