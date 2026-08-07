#include "op_rope.h"

#include "fpga_platform_config.h"
#include "ip_registry.h"

#define ROPE_CTRL_AP_CTRL 0x00U
#define ROPE_CTRL_Q_PROJ 0x10U
#define ROPE_CTRL_K_PROJ 0x1CU
#define ROPE_CTRL_COS 0x28U
#define ROPE_CTRL_SIN 0x34U
#define ROPE_CTRL_Q_STATES 0x40U
#define ROPE_CTRL_K_STATES 0x4CU
#define ROPE_CTRL_B 0x58U
#define ROPE_CTRL_T 0x60U
#define ROPE_BATCH_SIZE 1U
#define ROPE_MAX_TOKENS 36U
#define ROPE_NUM_HEADS 14U
#define ROPE_NUM_KV_HEADS 2U
#define ROPE_HEAD_DIM 64U
#define ROPE_BF16_BYTES 2U
#define ROPE_IP_TIMEOUT_POLLS 50000000U
#define ROPE_IP_PROGRESS_POLLS 5000000U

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

    Xil_Out32(base + ROPE_CTRL_AP_CTRL, 1U);
    do {
        ctrl = Xil_In32(base + ROPE_CTRL_AP_CTRL);
        ++polls;
        if ((polls % ROPE_IP_PROGRESS_POLLS) == 0U) {
            xil_printf("[RoPE] polling ctrl=0x%08lx polls=%lu\r\n", (unsigned long)ctrl, (unsigned long)polls);
        }
        if ((ctrl & 0x2U) != 0U) {
            xil_printf("[RoPE] ip done ctrl=0x%08lx polls=%lu\r\n", (unsigned long)ctrl, (unsigned long)polls);
            return FPGA_STATUS_OK;
        }
        if (polls > ROPE_IP_TIMEOUT_POLLS) {
            xil_printf("[RoPE] ip timeout ctrl=0x%08lx polls=%lu\r\n", (unsigned long)ctrl, (unsigned long)polls);
            return FPGA_STATUS_TIMEOUT;
        }
    } while (1);
}
#endif

fpga_status_t op_rope_run(
    const fpga_buffer_t *q_input,
    const fpga_buffer_t *k_input,
    const fpga_buffer_t *rope_table,
    const fpga_buffer_t *q_output,
    const fpga_buffer_t *k_output,
    const rope_params_t *params)
{
    const fpga_ip_entry_t *ip = fpga_ip_get(FPGA_IP_ROPE);
    size_t q_bytes;
    size_t k_bytes;
    size_t table_each_bytes;
    uintptr_t cos_addr = 0U;
    uintptr_t sin_addr = 0U;
    if (q_input == 0 || k_input == 0 || rope_table == 0 ||
        q_output == 0 || k_output == 0 || params == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (params->token_count == 0U ||
        params->token_count > ROPE_MAX_TOKENS ||
        params->num_heads != ROPE_NUM_HEADS ||
        params->num_kv_heads != ROPE_NUM_KV_HEADS ||
        params->head_dim != ROPE_HEAD_DIM) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    q_bytes = (size_t)params->token_count * ROPE_NUM_HEADS * ROPE_HEAD_DIM * ROPE_BF16_BYTES;
    k_bytes = (size_t)params->token_count * ROPE_NUM_KV_HEADS * ROPE_HEAD_DIM * ROPE_BF16_BYTES;
    table_each_bytes = (size_t)params->token_count * ROPE_HEAD_DIM * ROPE_BF16_BYTES;
    if (q_input->bytes < q_bytes ||
        k_input->bytes < k_bytes ||
        rope_table->bytes < 2U * table_each_bytes ||
        q_output->bytes < q_bytes ||
        k_output->bytes < k_bytes) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (ip == 0 || ip->available == 0U) {
        return FPGA_STATUS_UNSUPPORTED;
    }

#ifdef XILINX_STANDALONE
    cos_addr = (uintptr_t)rope_table->addr;
    sin_addr = cos_addr + table_each_bytes;
    {
        static uint32_t printed = 0U;
        if (printed == 0U) {
            xil_printf("[RoPE] register wrapper active base=0x%08lx\r\n", (unsigned long)ip->baseaddr);
            printed = 1U;
        }
    }
    xil_printf(
        "[RoPE] ip start tokens=%lu q=%lu k=%lu table_each=%lu\r\n",
        (unsigned long)params->token_count,
        (unsigned long)q_bytes,
        (unsigned long)k_bytes,
        (unsigned long)table_each_bytes);
    xil_printf(
        "[RoPE] addr q_in=0x%08lx k_in=0x%08lx cos=0x%08lx sin=0x%08lx q_out=0x%08lx k_out=0x%08lx\r\n",
        (unsigned long)(uintptr_t)q_input->addr,
        (unsigned long)(uintptr_t)k_input->addr,
        (unsigned long)cos_addr,
        (unsigned long)sin_addr,
        (unsigned long)(uintptr_t)q_output->addr,
        (unsigned long)(uintptr_t)k_output->addr);

    fpga_flush_buffer(q_input);
    fpga_flush_buffer(k_input);
    fpga_flush_buffer(rope_table);
    fpga_flush_buffer(q_output);
    fpga_flush_buffer(k_output);
    write_addr64((uint32_t)ip->baseaddr, ROPE_CTRL_Q_STATES, (uintptr_t)q_output->addr);
    write_addr64((uint32_t)ip->baseaddr, ROPE_CTRL_K_STATES, (uintptr_t)k_output->addr);
    write_addr64((uint32_t)ip->baseaddr, ROPE_CTRL_Q_PROJ, (uintptr_t)q_input->addr);
    write_addr64((uint32_t)ip->baseaddr, ROPE_CTRL_K_PROJ, (uintptr_t)k_input->addr);
    write_addr64((uint32_t)ip->baseaddr, ROPE_CTRL_COS, cos_addr);
    write_addr64((uint32_t)ip->baseaddr, ROPE_CTRL_SIN, sin_addr);
    Xil_Out32((uint32_t)ip->baseaddr + ROPE_CTRL_B, ROPE_BATCH_SIZE);
    Xil_Out32((uint32_t)ip->baseaddr + ROPE_CTRL_T, params->token_count);

    {
        fpga_status_t start_status = start_and_wait((uint32_t)ip->baseaddr);
        if (start_status != FPGA_STATUS_OK) {
            return start_status;
        }
    }

    fpga_invalidate_buffer(q_output);
    fpga_invalidate_buffer(k_output);
    return FPGA_STATUS_OK;
#else
    (void)q_bytes;
    (void)k_bytes;
    (void)table_each_bytes;
    (void)cos_addr;
    (void)sin_addr;
    return FPGA_STATUS_UNSUPPORTED;
#endif
}
