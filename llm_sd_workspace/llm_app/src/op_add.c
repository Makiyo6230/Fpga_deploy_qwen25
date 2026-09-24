#include "op_add.h"

#include "fpga_platform_config.h"
#include "ip_registry.h"

#define ADD_CTRL_AP_CTRL 0x00U
#define ADD_CTRL_RESIDUAL 0x10U
#define ADD_CTRL_ATTENTION 0x1CU
#define ADD_CTRL_OUTPUT 0x28U
#define ADD_CTRL_T 0x34U
#define ADD_IP_TIMEOUT_POLLS 100000000U

#ifdef XILINX_STANDALONE
#include "xil_io.h"

static void write_addr64(uint32_t base, uint32_t offset, uintptr_t address)
{
    const uint64_t value = (uint64_t)address;
    Xil_Out32(base + offset, (uint32_t)value);
    Xil_Out32(base + offset + 4U, (uint32_t)(value >> 32));
}
#endif

fpga_status_t op_add_run(
    const fpga_buffer_t *input0,
    const fpga_buffer_t *input1,
    const fpga_buffer_t *output,
    const add_params_t *params)
{
    const fpga_ip_entry_t *ip = fpga_ip_get(FPGA_IP_ADD);
    if (input0 == 0 || input1 == 0 || output == 0 || params == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (params->element_count == 0U || (params->element_count % FPGA_HIDDEN_SIZE) != 0U) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (ip == 0 || ip->available == 0U) {
        return FPGA_STATUS_UNSUPPORTED;
    }

#ifdef XILINX_STANDALONE
    fpga_flush_buffer(input0);
    fpga_flush_buffer(input1);
    fpga_flush_buffer(output);

    write_addr64((uint32_t)ip->baseaddr, ADD_CTRL_RESIDUAL, (uintptr_t)input0->addr);
    write_addr64((uint32_t)ip->baseaddr, ADD_CTRL_ATTENTION, (uintptr_t)input1->addr);
    write_addr64((uint32_t)ip->baseaddr, ADD_CTRL_OUTPUT, (uintptr_t)output->addr);
    Xil_Out32((uint32_t)ip->baseaddr + ADD_CTRL_T, params->element_count / FPGA_HIDDEN_SIZE);
    Xil_Out32((uint32_t)ip->baseaddr + ADD_CTRL_AP_CTRL, 1U);

    {
        uint32_t polls = 0U;
        uint32_t ctrl;
        do {
            ctrl = Xil_In32((uint32_t)ip->baseaddr + ADD_CTRL_AP_CTRL);
            ++polls;
            if (polls > ADD_IP_TIMEOUT_POLLS) {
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
