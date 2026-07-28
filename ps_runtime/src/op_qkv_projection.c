#include "op_qkv_projection.h"

#include "fpga_platform_config.h"
#include "ip_registry.h"

#define QKV_CTRL_AP_CTRL 0x00U
#define QKV_CTRL_X 0x10U
#define QKV_CTRL_WQ 0x1CU
#define QKV_CTRL_BQ 0x28U
#define QKV_CTRL_WK 0x34U
#define QKV_CTRL_BK 0x40U
#define QKV_CTRL_WV 0x4CU
#define QKV_CTRL_BV 0x58U
#define QKV_CTRL_Q 0x64U
#define QKV_CTRL_K 0x70U
#define QKV_CTRL_V 0x7CU
#define QKV_CTRL_T 0x88U
#define QKV_IP_TIMEOUT_POLLS 300000000U
#define QKV_IP_PROGRESS_POLLS 5000000U

#ifdef XILINX_STANDALONE
#include "xil_io.h"
#include "xil_printf.h"

static void write_addr64(uint32_t base, uint32_t offset, uintptr_t address)
{
    const uint64_t value = (uint64_t)address;
    Xil_Out32(base + offset, (uint32_t)value);
    Xil_Out32(base + offset + 4U, (uint32_t)(value >> 32));
}
#endif

fpga_status_t op_qkv_projection_run(
    const fpga_buffer_t *input,
    const fpga_buffer_t *q_weight,
    const fpga_buffer_t *k_weight,
    const fpga_buffer_t *v_weight,
    const fpga_buffer_t *q_bias,
    const fpga_buffer_t *k_bias,
    const fpga_buffer_t *v_bias,
    const fpga_buffer_t *q_output,
    const fpga_buffer_t *k_output,
    const fpga_buffer_t *v_output,
    const qkv_projection_params_t *params)
{
    const fpga_ip_entry_t *ip = fpga_ip_get(FPGA_IP_QKV_PROJECTION);
    if (input == 0 || q_weight == 0 || k_weight == 0 || v_weight == 0 ||
        q_bias == 0 || k_bias == 0 || v_bias == 0 ||
        q_output == 0 || k_output == 0 || v_output == 0 || params == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (params->row_count == 0U ||
        params->hidden_size != FPGA_HIDDEN_SIZE ||
        params->num_heads != 14U ||
        params->num_kv_heads != 2U ||
        params->head_dim != 64U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (ip == 0 || ip->available == 0U) {
#ifdef XILINX_STANDALONE
        xil_printf("[QKV] unsupported: registry unavailable\r\n");
#endif
        return FPGA_STATUS_UNSUPPORTED;
    }

#ifdef XILINX_STANDALONE
    {
        static uint32_t printed = 0U;
        if (printed == 0U) {
            xil_printf("[QKV] register wrapper active base=0x%08lx\r\n", (unsigned long)ip->baseaddr);
            printed = 1U;
        }
    }

    xil_printf(
        "[QKV] ip start rows=%lu x=%lu wq=%lu wk=%lu wv=%lu bq=%lu bk=%lu bv=%lu q=%lu k=%lu v=%lu\r\n",
        (unsigned long)params->row_count,
        (unsigned long)input->bytes,
        (unsigned long)q_weight->bytes,
        (unsigned long)k_weight->bytes,
        (unsigned long)v_weight->bytes,
        (unsigned long)q_bias->bytes,
        (unsigned long)k_bias->bytes,
        (unsigned long)v_bias->bytes,
        (unsigned long)q_output->bytes,
        (unsigned long)k_output->bytes,
        (unsigned long)v_output->bytes);
    xil_printf(
        "[QKV] addr x=0x%08lx wq=0x%08lx wk=0x%08lx wv=0x%08lx q=0x%08lx k=0x%08lx v=0x%08lx\r\n",
        (unsigned long)(uintptr_t)input->addr,
        (unsigned long)(uintptr_t)q_weight->addr,
        (unsigned long)(uintptr_t)k_weight->addr,
        (unsigned long)(uintptr_t)v_weight->addr,
        (unsigned long)(uintptr_t)q_output->addr,
        (unsigned long)(uintptr_t)k_output->addr,
        (unsigned long)(uintptr_t)v_output->addr);

    xil_printf("[QKV] flush input/weights/output begin\r\n");
    fpga_flush_buffer(input);
    fpga_flush_buffer(q_weight);
    fpga_flush_buffer(k_weight);
    fpga_flush_buffer(v_weight);
    fpga_flush_buffer(q_bias);
    fpga_flush_buffer(k_bias);
    fpga_flush_buffer(v_bias);
    fpga_flush_buffer(q_output);
    fpga_flush_buffer(k_output);
    fpga_flush_buffer(v_output);
    xil_printf("[QKV] flush input/weights/output done\r\n");

    xil_printf("[QKV] program registers begin\r\n");
    write_addr64((uint32_t)ip->baseaddr, QKV_CTRL_X, (uintptr_t)input->addr);
    write_addr64((uint32_t)ip->baseaddr, QKV_CTRL_WQ, (uintptr_t)q_weight->addr);
    write_addr64((uint32_t)ip->baseaddr, QKV_CTRL_BQ, (uintptr_t)q_bias->addr);
    write_addr64((uint32_t)ip->baseaddr, QKV_CTRL_WK, (uintptr_t)k_weight->addr);
    write_addr64((uint32_t)ip->baseaddr, QKV_CTRL_BK, (uintptr_t)k_bias->addr);
    write_addr64((uint32_t)ip->baseaddr, QKV_CTRL_WV, (uintptr_t)v_weight->addr);
    write_addr64((uint32_t)ip->baseaddr, QKV_CTRL_BV, (uintptr_t)v_bias->addr);
    write_addr64((uint32_t)ip->baseaddr, QKV_CTRL_Q, (uintptr_t)q_output->addr);
    write_addr64((uint32_t)ip->baseaddr, QKV_CTRL_K, (uintptr_t)k_output->addr);
    write_addr64((uint32_t)ip->baseaddr, QKV_CTRL_V, (uintptr_t)v_output->addr);
    Xil_Out32((uint32_t)ip->baseaddr + QKV_CTRL_T, params->row_count);
    xil_printf("[QKV] program registers done\r\n");

    xil_printf("[QKV] ap_start write begin\r\n");
    Xil_Out32((uint32_t)ip->baseaddr + QKV_CTRL_AP_CTRL, 1U);
    xil_printf("[QKV] ap_start write done\r\n");
    xil_printf(
        "[QKV] ctrl after start=0x%08lx\r\n",
        (unsigned long)Xil_In32((uint32_t)ip->baseaddr + QKV_CTRL_AP_CTRL));

    {
        uint32_t polls = 0U;
        uint32_t ctrl;
        do {
            ctrl = Xil_In32((uint32_t)ip->baseaddr + QKV_CTRL_AP_CTRL);
            ++polls;
            if ((polls % QKV_IP_PROGRESS_POLLS) == 0U) {
                xil_printf(
                    "[QKV] polling ctrl=0x%08lx polls=%lu\r\n",
                    (unsigned long)ctrl,
                    (unsigned long)polls);
            }
            if (polls > QKV_IP_TIMEOUT_POLLS) {
                xil_printf(
                    "[QKV] ip timeout ctrl=0x%08lx polls=%lu\r\n",
                    (unsigned long)ctrl,
                    (unsigned long)polls);
                return FPGA_STATUS_TIMEOUT;
            }
        } while ((ctrl & 0x2U) == 0U);
        xil_printf(
            "[QKV] ip done ctrl=0x%08lx polls=%lu\r\n",
            (unsigned long)ctrl,
            (unsigned long)polls);
    }

    xil_printf("[QKV] invalidate outputs begin\r\n");
    fpga_invalidate_buffer(q_output);
    fpga_invalidate_buffer(k_output);
    fpga_invalidate_buffer(v_output);
    xil_printf("[QKV] invalidate outputs done\r\n");
    return FPGA_STATUS_OK;
#else
    return FPGA_STATUS_UNSUPPORTED;
#endif
}
