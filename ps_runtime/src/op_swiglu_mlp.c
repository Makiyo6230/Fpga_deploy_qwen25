#include "op_swiglu_mlp.h"

#include "fpga_platform_config.h"
#include "ip_registry.h"

#define SWIGLU_MLP_CTRL_AP_CTRL 0x00U
#define SWIGLU_MLP_CTRL_X 0x10U
#define SWIGLU_MLP_CTRL_W_GATE 0x1CU
#define SWIGLU_MLP_CTRL_W_UP 0x28U
#define SWIGLU_MLP_CTRL_W_DOWN 0x34U
#define SWIGLU_MLP_CTRL_OUT_R 0x40U
#define SWIGLU_MLP_FIXED_ROWS 36U
#define SWIGLU_MLP_HIDDEN_SIZE 896U
#define SWIGLU_MLP_INTERMEDIATE_SIZE 4864U
#define SWIGLU_MLP_FP16_BYTES 2U
#define SWIGLU_MLP_FP32_BYTES 4U
#define SWIGLU_MLP_FIXED_INPUT_BYTES \
    (SWIGLU_MLP_FIXED_ROWS * SWIGLU_MLP_HIDDEN_SIZE * SWIGLU_MLP_FP16_BYTES)
#define SWIGLU_MLP_FIXED_OUTPUT_BYTES \
    (SWIGLU_MLP_FIXED_ROWS * SWIGLU_MLP_HIDDEN_SIZE * SWIGLU_MLP_FP32_BYTES)
#define SWIGLU_MLP_GATE_WEIGHT_BYTES \
    (SWIGLU_MLP_INTERMEDIATE_SIZE * SWIGLU_MLP_HIDDEN_SIZE * SWIGLU_MLP_FP16_BYTES)
#define SWIGLU_MLP_UP_WEIGHT_BYTES SWIGLU_MLP_GATE_WEIGHT_BYTES
#define SWIGLU_MLP_DOWN_WEIGHT_BYTES \
    (SWIGLU_MLP_HIDDEN_SIZE * SWIGLU_MLP_INTERMEDIATE_SIZE * SWIGLU_MLP_FP16_BYTES)
#define SWIGLU_MLP_IP_TIMEOUT_POLLS 50000000U
#define SWIGLU_MLP_IP_PROGRESS_POLLS 5000000U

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

fpga_status_t op_swiglu_mlp_run(
    const fpga_buffer_t *input,
    const fpga_buffer_t *gate_weight,
    const fpga_buffer_t *up_weight,
    const fpga_buffer_t *down_weight,
    const fpga_buffer_t *output,
    const swiglu_mlp_params_t *params)
{
    const fpga_ip_entry_t *ip = fpga_ip_get(FPGA_IP_SWIGLU_MLP);
    if (input == 0 || gate_weight == 0 || up_weight == 0 ||
        down_weight == 0 || output == 0 || params == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (params->row_count == 0U ||
        params->row_count > SWIGLU_MLP_FIXED_ROWS ||
        params->hidden_size != SWIGLU_MLP_HIDDEN_SIZE ||
        params->intermediate_size != SWIGLU_MLP_INTERMEDIATE_SIZE ||
        input->bytes < SWIGLU_MLP_FIXED_INPUT_BYTES ||
        gate_weight->bytes != SWIGLU_MLP_GATE_WEIGHT_BYTES ||
        up_weight->bytes != SWIGLU_MLP_UP_WEIGHT_BYTES ||
        down_weight->bytes != SWIGLU_MLP_DOWN_WEIGHT_BYTES ||
        output->bytes < SWIGLU_MLP_FIXED_OUTPUT_BYTES) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (ip == 0 || ip->available == 0U) {
        return FPGA_STATUS_UNSUPPORTED;
    }

#ifdef XILINX_STANDALONE
    {
        static uint32_t printed = 0U;
        if (printed == 0U) {
            xil_printf(
                "[SwiGLU] register wrapper active base=0x%08lx\r\n",
                (unsigned long)ip->baseaddr);
            printed = 1U;
        }
        xil_printf(
            "[SwiGLU] ip start rows=%lu input=%lu gate=%lu up=%lu down=%lu out=%lu\r\n",
            (unsigned long)params->row_count,
            (unsigned long)input->bytes,
            (unsigned long)gate_weight->bytes,
            (unsigned long)up_weight->bytes,
            (unsigned long)down_weight->bytes,
            (unsigned long)output->bytes);
        xil_printf(
            "[SwiGLU] addr x=0x%08lx gate=0x%08lx up=0x%08lx down=0x%08lx out=0x%08lx\r\n",
            (unsigned long)(uintptr_t)input->addr,
            (unsigned long)(uintptr_t)gate_weight->addr,
            (unsigned long)(uintptr_t)up_weight->addr,
            (unsigned long)(uintptr_t)down_weight->addr,
            (unsigned long)(uintptr_t)output->addr);
    }

    xil_printf("[SwiGLU] flush input begin\r\n");
    fpga_flush_buffer(input);
    xil_printf("[SwiGLU] flush input done\r\n");

    xil_printf("[SwiGLU] flush gate begin\r\n");
    fpga_flush_buffer(gate_weight);
    xil_printf("[SwiGLU] flush gate done\r\n");

    xil_printf("[SwiGLU] flush up begin\r\n");
    fpga_flush_buffer(up_weight);
    xil_printf("[SwiGLU] flush up done\r\n");

    xil_printf("[SwiGLU] flush down begin\r\n");
    fpga_flush_buffer(down_weight);
    xil_printf("[SwiGLU] flush down done\r\n");

    xil_printf("[SwiGLU] flush output begin\r\n");
    fpga_flush_buffer(output);
    xil_printf("[SwiGLU] flush output done\r\n");

    xil_printf("[SwiGLU] program x begin offset=0x%02lx\r\n", (unsigned long)SWIGLU_MLP_CTRL_X);
    write_addr64((uint32_t)ip->baseaddr, SWIGLU_MLP_CTRL_X, (uintptr_t)input->addr);
    xil_printf("[SwiGLU] program x done\r\n");

    xil_printf("[SwiGLU] program gate begin offset=0x%02lx\r\n", (unsigned long)SWIGLU_MLP_CTRL_W_GATE);
    write_addr64((uint32_t)ip->baseaddr, SWIGLU_MLP_CTRL_W_GATE, (uintptr_t)gate_weight->addr);
    xil_printf("[SwiGLU] program gate done\r\n");

    xil_printf("[SwiGLU] program up begin offset=0x%02lx\r\n", (unsigned long)SWIGLU_MLP_CTRL_W_UP);
    write_addr64((uint32_t)ip->baseaddr, SWIGLU_MLP_CTRL_W_UP, (uintptr_t)up_weight->addr);
    xil_printf("[SwiGLU] program up done\r\n");

    xil_printf("[SwiGLU] program down begin offset=0x%02lx\r\n", (unsigned long)SWIGLU_MLP_CTRL_W_DOWN);
    write_addr64((uint32_t)ip->baseaddr, SWIGLU_MLP_CTRL_W_DOWN, (uintptr_t)down_weight->addr);
    xil_printf("[SwiGLU] program down done\r\n");

    xil_printf("[SwiGLU] program out begin offset=0x%02lx\r\n", (unsigned long)SWIGLU_MLP_CTRL_OUT_R);
    write_addr64((uint32_t)ip->baseaddr, SWIGLU_MLP_CTRL_OUT_R, (uintptr_t)output->addr);
    xil_printf("[SwiGLU] program out done\r\n");

    xil_printf("[SwiGLU] ap_start write begin\r\n");
    Xil_Out32((uint32_t)ip->baseaddr + SWIGLU_MLP_CTRL_AP_CTRL, 1U);
    xil_printf("[SwiGLU] ap_start write done\r\n");
    xil_printf(
        "[SwiGLU] ctrl after start=0x%08lx\r\n",
        (unsigned long)Xil_In32((uint32_t)ip->baseaddr + SWIGLU_MLP_CTRL_AP_CTRL));

    {
        uint32_t polls = 0U;
        uint32_t ctrl;
        do {
            ctrl = Xil_In32((uint32_t)ip->baseaddr + SWIGLU_MLP_CTRL_AP_CTRL);
            ++polls;
            if ((polls % SWIGLU_MLP_IP_PROGRESS_POLLS) == 0U) {
                xil_printf(
                    "[SwiGLU] polling ctrl=0x%08lx polls=%lu\r\n",
                    (unsigned long)ctrl,
                    (unsigned long)polls);
            }
            if (polls > SWIGLU_MLP_IP_TIMEOUT_POLLS) {
                xil_printf(
                    "[SwiGLU] ip timeout ctrl=0x%08lx polls=%lu\r\n",
                    (unsigned long)ctrl,
                    (unsigned long)polls);
                return FPGA_STATUS_TIMEOUT;
            }
        } while ((ctrl & 0x2U) == 0U);
        xil_printf(
            "[SwiGLU] ip done ctrl=0x%08lx polls=%lu\r\n",
            (unsigned long)ctrl,
            (unsigned long)polls);
    }

    fpga_invalidate_buffer(output);
    return FPGA_STATUS_OK;
#else
    return FPGA_STATUS_UNSUPPORTED;
#endif
}
