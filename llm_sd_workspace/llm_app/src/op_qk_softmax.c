#include "op_qk_softmax.h"

#include "fpga_platform_config.h"
#include "ip_registry.h"

#define QK_CTRL_AP_CTRL 0x00U
#define QK_CTRL_IN_Q 0x10U
#define QK_CTRL_IN_K 0x1CU
#define QK_CTRL_IN_V 0x28U
#define QK_CTRL_ATTN_OUTPUT 0x34U
#define QK_CTRL_ATTN_WEIGHTS 0x40U
#define QK_CTRL_B 0x4CU
#define QK_CTRL_T 0x54U
#define QK_CTRL_CL 0x5CU
#define QK_CTRL_CAUSAL 0x64U
#define QK_CTRL_PL_K_CACHE 0x6CU
#define QK_CTRL_PL_V_CACHE 0x78U
#define QK_CTRL_LAYER_ID 0x84U
#define QK_CTRL_CACHE_STRIDE 0x8CU
#define QK_CTRL_USE_PL_KV 0x94U
#define QK_MAX_QUERY_LEN 36U
#define QK_NUM_HEADS 14U
#define QK_NUM_KV_HEADS 2U
#define QK_HEAD_DIM 64U
#define QK_MAX_CACHE_LEN 2048U
#define QK_BF16_BYTES 2U
#define QK_LAYER_COUNT 24U
#define QK_PL_CACHE_STRIDE 2048U
#define QK_IP_TIMEOUT_POLLS 100000000U
#define QK_IP_PROGRESS_POLLS 5000000U

#ifdef XILINX_STANDALONE
#include "xil_io.h"
#include "xil_printf.h"

static void write_addr64(uint32_t base, uint32_t offset, uintptr_t address)
{
    const uint64_t value = (uint64_t)address;
    Xil_Out32(base + offset, (uint32_t)value);
    Xil_Out32(base + offset + 4U, (uint32_t)(value >> 32));
}

static fpga_status_t start_and_wait(uint32_t base)
{
    uint32_t polls = 0U;
    uint32_t ctrl = 0U;

    Xil_Out32(base + QK_CTRL_AP_CTRL, 1U);
    do {
        ctrl = Xil_In32(base + QK_CTRL_AP_CTRL);
        ++polls;
        if ((polls % QK_IP_PROGRESS_POLLS) == 0U) {
            xil_printf("[QKSoftmax] polling ctrl=0x%08lx polls=%lu\r\n", (unsigned long)ctrl, (unsigned long)polls);
        }
        if ((ctrl & 0x2U) != 0U) {
            xil_printf("[QKSoftmax] ip done ctrl=0x%08lx polls=%lu\r\n", (unsigned long)ctrl, (unsigned long)polls);
            return FPGA_STATUS_OK;
        }
        if (polls > QK_IP_TIMEOUT_POLLS) {
            xil_printf("[QKSoftmax] ip timeout ctrl=0x%08lx polls=%lu\r\n", (unsigned long)ctrl, (unsigned long)polls);
            return FPGA_STATUS_TIMEOUT;
        }
    } while (1);
}
#endif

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

    (void)q_input;
    (void)k_input;
    (void)mask;
    (void)prob_output;
    (void)params;
    return FPGA_STATUS_UNSUPPORTED;
}

fpga_status_t op_qk_softmax_attention_run(
    const fpga_buffer_t *q_input,
    const fpga_buffer_t *k_input,
    const fpga_buffer_t *v_input,
    const fpga_buffer_t *context_output,
    const fpga_buffer_t *prob_output,
    const qk_softmax_params_t *params)
{
    const fpga_ip_entry_t *ip = fpga_ip_get(FPGA_IP_QK_SOFTMAX);
    size_t q_bytes;
    size_t kv_bytes;
    size_t context_bytes;
    size_t weights_bytes;
    uint32_t cache_stride;
    if (q_input == 0 ||
        context_output == 0 || prob_output == 0 || params == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    cache_stride = (params->cache_stride == 0U) ? QK_PL_CACHE_STRIDE : params->cache_stride;
    if (params->query_len == 0U ||
        params->query_len > QK_MAX_QUERY_LEN ||
        params->key_len == 0U ||
        params->key_len > QK_MAX_CACHE_LEN ||
        params->num_heads != QK_NUM_HEADS ||
        params->num_kv_heads != QK_NUM_KV_HEADS ||
        params->head_dim != QK_HEAD_DIM ||
        params->causal > 1U ||
        params->layer_id >= QK_LAYER_COUNT ||
        cache_stride != QK_PL_CACHE_STRIDE ||
        params->use_pl_kv > 1U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (params->use_pl_kv == 0U && (k_input == 0 || v_input == 0)) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    q_bytes = QK_NUM_HEADS * params->query_len * QK_HEAD_DIM * QK_BF16_BYTES;
    kv_bytes = QK_NUM_KV_HEADS * params->key_len * QK_HEAD_DIM * QK_BF16_BYTES;
    context_bytes = q_bytes;
    weights_bytes = QK_NUM_HEADS * params->query_len * params->key_len * QK_BF16_BYTES;
    if (q_input->bytes < q_bytes ||
        context_output->bytes < context_bytes ||
        prob_output->bytes < weights_bytes) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (params->use_pl_kv == 0U &&
        (k_input->bytes < kv_bytes || v_input->bytes < kv_bytes)) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (ip == 0 || ip->available == 0U) {
        return FPGA_STATUS_UNSUPPORTED;
    }

#ifdef XILINX_STANDALONE
    {
        static uint32_t printed = 0U;
        if (printed == 0U) {
            xil_printf("[QKSoftmax] register wrapper active base=0x%08lx\r\n", (unsigned long)ip->baseaddr);
            printed = 1U;
        }
    }
    xil_printf(
        "[QKSoftmax] ip start q=%lu kv=%lu context=%lu weights=%lu\r\n",
        (unsigned long)q_bytes,
        (unsigned long)kv_bytes,
        (unsigned long)context_bytes,
        (unsigned long)weights_bytes);
    xil_printf(
        "[QKSoftmax] addr q=0x%08lx k=0x%08lx v=0x%08lx context=0x%08lx weights=0x%08lx\r\n",
        (unsigned long)(uintptr_t)q_input->addr,
        (unsigned long)(uintptr_t)(k_input != 0 ? k_input->addr : 0),
        (unsigned long)(uintptr_t)(v_input != 0 ? v_input->addr : 0),
        (unsigned long)(uintptr_t)context_output->addr,
        (unsigned long)(uintptr_t)prob_output->addr);
    xil_printf(
        "[QKSoftmax] pl_kv=%lu layer=%lu cache_stride=%lu k_cache=0x%08lx v_cache=0x%08lx\r\n",
        (unsigned long)params->use_pl_kv,
        (unsigned long)params->layer_id,
        (unsigned long)cache_stride,
        (unsigned long)params->pl_k_cache_addr,
        (unsigned long)params->pl_v_cache_addr);

    fpga_flush_buffer(q_input);
    if (params->use_pl_kv == 0U) {
        fpga_flush_buffer(k_input);
        fpga_flush_buffer(v_input);
    }
    fpga_flush_buffer(context_output);
    fpga_flush_buffer(prob_output);
    write_addr64((uint32_t)ip->baseaddr, QK_CTRL_ATTN_OUTPUT, (uintptr_t)context_output->addr);
    write_addr64((uint32_t)ip->baseaddr, QK_CTRL_ATTN_WEIGHTS, (uintptr_t)prob_output->addr);
    write_addr64((uint32_t)ip->baseaddr, QK_CTRL_IN_Q, (uintptr_t)q_input->addr);
    write_addr64((uint32_t)ip->baseaddr, QK_CTRL_IN_K, (uintptr_t)(k_input != 0 ? k_input->addr : 0));
    write_addr64((uint32_t)ip->baseaddr, QK_CTRL_IN_V, (uintptr_t)(v_input != 0 ? v_input->addr : 0));
    Xil_Out32((uint32_t)ip->baseaddr + QK_CTRL_B, 1U);
    Xil_Out32((uint32_t)ip->baseaddr + QK_CTRL_T, params->query_len);
    Xil_Out32((uint32_t)ip->baseaddr + QK_CTRL_CL, params->key_len);
    Xil_Out32((uint32_t)ip->baseaddr + QK_CTRL_CAUSAL, params->causal);
    write_addr64((uint32_t)ip->baseaddr, QK_CTRL_PL_K_CACHE, (uintptr_t)params->pl_k_cache_addr);
    write_addr64((uint32_t)ip->baseaddr, QK_CTRL_PL_V_CACHE, (uintptr_t)params->pl_v_cache_addr);
    Xil_Out32((uint32_t)ip->baseaddr + QK_CTRL_LAYER_ID, params->layer_id);
    Xil_Out32((uint32_t)ip->baseaddr + QK_CTRL_CACHE_STRIDE, cache_stride);
    Xil_Out32((uint32_t)ip->baseaddr + QK_CTRL_USE_PL_KV, params->use_pl_kv);

    {
        fpga_status_t start_status = start_and_wait((uint32_t)ip->baseaddr);
        if (start_status != FPGA_STATUS_OK) {
            return start_status;
        }
    }

    fpga_invalidate_buffer(context_output);
    fpga_invalidate_buffer(prob_output);
    return FPGA_STATUS_OK;
#else
    (void)q_bytes;
    (void)kv_bytes;
    (void)context_bytes;
    (void)weights_bytes;
    return FPGA_STATUS_UNSUPPORTED;
#endif
}
