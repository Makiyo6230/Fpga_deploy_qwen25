#include "op_attention_out_proj.h"

#include "fpga_platform_config.h"
#include "ip_registry.h"

#define ATTN_OUT_CTRL_AP_CTRL 0x00U
#define ATTN_OUT_CTRL_X 0x10U
#define ATTN_OUT_CTRL_WEIGHT 0x1CU
#define ATTN_OUT_CTRL_Y 0x28U
#define ATTN_OUT_CTRL_T 0x34U
#define ATTN_OUT_IP_TIMEOUT_POLLS 300000000U
#define ATTN_OUT_IP_PROGRESS_POLLS 5000000U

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

fpga_status_t op_attention_out_proj_run(
    const fpga_buffer_t *input,
    const fpga_buffer_t *weight,
    const fpga_buffer_t *output,
    const attention_out_proj_params_t *params)
{
    const fpga_ip_entry_t *ip = fpga_ip_get(FPGA_IP_ATTENTION_OUT_PROJ);
    if (input == 0 || weight == 0 || output == 0 || params == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (params->row_count == 0U || params->hidden_size != FPGA_HIDDEN_SIZE) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (ip == 0 || ip->available == 0U) {
        return FPGA_STATUS_UNSUPPORTED;
    }

#ifdef XILINX_STANDALONE
    {
        static uint32_t printed = 0U;
        if (printed == 0U) {
            xil_printf("[AttentionOut] register wrapper active base=0x%08lx\r\n", (unsigned long)ip->baseaddr);
            printed = 1U;
        }
    }

    xil_printf(
        "[AttentionOut] ip start rows=%lu input=%lu weight=%lu out=%lu\r\n",
        (unsigned long)params->row_count,
        (unsigned long)input->bytes,
        (unsigned long)weight->bytes,
        (unsigned long)output->bytes);
    xil_printf(
        "[AttentionOut] addr x=0x%08lx weight=0x%08lx out=0x%08lx\r\n",
        (unsigned long)(uintptr_t)input->addr,
        (unsigned long)(uintptr_t)weight->addr,
        (unsigned long)(uintptr_t)output->addr);

    xil_printf("[AttentionOut] flush input begin\r\n");
    fpga_flush_buffer(input);
    xil_printf("[AttentionOut] flush input done\r\n");
    xil_printf("[AttentionOut] flush weight begin\r\n");
    fpga_flush_buffer(weight);
    xil_printf("[AttentionOut] flush weight done\r\n");
    xil_printf("[AttentionOut] flush output begin\r\n");
    fpga_flush_buffer(output);
    xil_printf("[AttentionOut] flush output done\r\n");

    xil_printf("[AttentionOut] program x begin offset=0x%02lx\r\n", (unsigned long)ATTN_OUT_CTRL_X);
    write_addr64((uint32_t)ip->baseaddr, ATTN_OUT_CTRL_X, (uintptr_t)input->addr);
    xil_printf("[AttentionOut] program x done\r\n");
    xil_printf("[AttentionOut] program weight begin offset=0x%02lx\r\n", (unsigned long)ATTN_OUT_CTRL_WEIGHT);
    write_addr64((uint32_t)ip->baseaddr, ATTN_OUT_CTRL_WEIGHT, (uintptr_t)weight->addr);
    xil_printf("[AttentionOut] program weight done\r\n");
    xil_printf("[AttentionOut] program y begin offset=0x%02lx\r\n", (unsigned long)ATTN_OUT_CTRL_Y);
    write_addr64((uint32_t)ip->baseaddr, ATTN_OUT_CTRL_Y, (uintptr_t)output->addr);
    xil_printf("[AttentionOut] program y done\r\n");
    xil_printf("[AttentionOut] program T begin offset=0x%02lx\r\n", (unsigned long)ATTN_OUT_CTRL_T);
    Xil_Out32((uint32_t)ip->baseaddr + ATTN_OUT_CTRL_T, params->row_count);
    xil_printf("[AttentionOut] program T done\r\n");

    xil_printf("[AttentionOut] ap_start write begin\r\n");
    Xil_Out32((uint32_t)ip->baseaddr + ATTN_OUT_CTRL_AP_CTRL, 1U);
    xil_printf("[AttentionOut] ap_start write done\r\n");
    xil_printf(
        "[AttentionOut] ctrl after start=0x%08lx\r\n",
        (unsigned long)Xil_In32((uint32_t)ip->baseaddr + ATTN_OUT_CTRL_AP_CTRL));

    {
        uint32_t polls = 0U;
        uint32_t ctrl;
        do {
            ctrl = Xil_In32((uint32_t)ip->baseaddr + ATTN_OUT_CTRL_AP_CTRL);
            ++polls;
            if ((polls % ATTN_OUT_IP_PROGRESS_POLLS) == 0U) {
                xil_printf(
                    "[AttentionOut] polling ctrl=0x%08lx polls=%lu\r\n",
                    (unsigned long)ctrl,
                    (unsigned long)polls);
            }
            if (polls > ATTN_OUT_IP_TIMEOUT_POLLS) {
                xil_printf(
                    "[AttentionOut] ip timeout ctrl=0x%08lx polls=%lu\r\n",
                    (unsigned long)ctrl,
                    (unsigned long)polls);
                return FPGA_STATUS_TIMEOUT;
            }
        } while ((ctrl & 0x2U) == 0U);
        xil_printf(
            "[AttentionOut] ip done ctrl=0x%08lx polls=%lu\r\n",
            (unsigned long)ctrl,
            (unsigned long)polls);
    }

    xil_printf("[AttentionOut] invalidate output begin\r\n");
    fpga_invalidate_buffer(output);
    xil_printf("[AttentionOut] invalidate output done\r\n");
    return FPGA_STATUS_OK;
#else
    return FPGA_STATUS_UNSUPPORTED;
#endif
}
