#include "op_attention_out_proj.h"

#include "fpga_platform_config.h"
#include "ip_registry.h"

#define ATTN_OUT_CTRL_AP_CTRL 0x00U
#define ATTN_OUT_CTRL_X 0x10U
#define ATTN_OUT_CTRL_WEIGHT 0x1CU
#define ATTN_OUT_CTRL_Y 0x28U
#define ATTN_OUT_CTRL_T 0x34U
#define ATTN_OUT_IP_TIMEOUT_POLLS 300000000U

#ifdef XILINX_STANDALONE
#include "xil_io.h"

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
    fpga_flush_buffer(input);
    fpga_flush_buffer(weight);
    fpga_flush_buffer(output);

    write_addr64((uint32_t)ip->baseaddr, ATTN_OUT_CTRL_X, (uintptr_t)input->addr);
    write_addr64((uint32_t)ip->baseaddr, ATTN_OUT_CTRL_WEIGHT, (uintptr_t)weight->addr);
    write_addr64((uint32_t)ip->baseaddr, ATTN_OUT_CTRL_Y, (uintptr_t)output->addr);
    Xil_Out32((uint32_t)ip->baseaddr + ATTN_OUT_CTRL_T, params->row_count);
    Xil_Out32((uint32_t)ip->baseaddr + ATTN_OUT_CTRL_AP_CTRL, 1U);

    {
        uint32_t polls = 0U;
        uint32_t ctrl;
        do {
            ctrl = Xil_In32((uint32_t)ip->baseaddr + ATTN_OUT_CTRL_AP_CTRL);
            ++polls;
            if (polls > ATTN_OUT_IP_TIMEOUT_POLLS) {
                return FPGA_STATUS_TIMEOUT;
            }
        } while ((ctrl & 0x2U) == 0U);
    }

    fpga_invalidate_buffer(output);
    return FPGA_STATUS_OK;
#else
    return FPGA_STATUS_UNSUPPORTED;
#endif
}
