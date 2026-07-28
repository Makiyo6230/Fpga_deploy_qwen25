#include "op_rmsnorm.h"

#include <string.h>

#include "fpga_platform_config.h"

#ifdef XILINX_STANDALONE
#include "xil_io.h"
#include "xil_printf.h"
#endif

#define RMSNORM_CTRL_AP_CTRL 0x00U
#define RMSNORM_IP_TIMEOUT_POLLS 50000000U
#define RMSNORM_IP_PROGRESS_POLLS 5000000U

#if defined(HAVE_QWEN25_RMSNORM_BF16_DRIVER)
#include "xparameters.h"
#include "xqwen25_rmsnorm_bf16.h"
#include "xstatus.h"

#ifndef RMSNORM_DEVICE_ID
#if defined(XPAR_XQWEN25_RMSNORM_BF16_0_DEVICE_ID)
#define RMSNORM_DEVICE_ID XPAR_XQWEN25_RMSNORM_BF16_0_DEVICE_ID
#elif defined(XPAR_QWEN25_RMSNORM_BF16_0_DEVICE_ID)
#define RMSNORM_DEVICE_ID XPAR_QWEN25_RMSNORM_BF16_0_DEVICE_ID
#else
#error "Cannot find qwen25_rmsnorm_bf16 device ID macro in xparameters.h"
#endif
#endif

static XQwen25_rmsnorm_bf16 g_rmsnorm_ip;
static int g_rmsnorm_ready = 0;

static fpga_status_t rmsnorm_init_once(void)
{
    int status;
    if (g_rmsnorm_ready != 0) {
        return FPGA_STATUS_OK;
    }
    status = XQwen25_rmsnorm_bf16_Initialize(&g_rmsnorm_ip, RMSNORM_DEVICE_ID);
    if (status != XST_SUCCESS) {
        return FPGA_STATUS_IP_NOT_READY;
    }
    g_rmsnorm_ready = 1;
#ifdef XILINX_STANDALONE
    xil_printf(
        "[RMSNorm] qwen25 driver active base=0x%08lx device=%lu\r\n",
        (unsigned long)g_rmsnorm_ip.Control_BaseAddress,
        (unsigned long)RMSNORM_DEVICE_ID);
#endif
    return FPGA_STATUS_OK;
}
#elif defined(XILINX_STANDALONE)
#include "xparameters.h"
#include "xrmsnorm_layer0_prefill.h"
#include "xstatus.h"

#ifndef RMSNORM_DEVICE_ID
#if defined(XPAR_XRMSNORM_LAYER0_PREFILL_0_DEVICE_ID)
#define RMSNORM_DEVICE_ID XPAR_XRMSNORM_LAYER0_PREFILL_0_DEVICE_ID
#elif defined(XPAR_RMSNORM_LAYER0_PREFILL_0_DEVICE_ID)
#define RMSNORM_DEVICE_ID XPAR_RMSNORM_LAYER0_PREFILL_0_DEVICE_ID
#else
#error "Cannot find RMSNorm legacy HLS IP device ID macro in xparameters.h"
#endif
#endif

#define RMSNORM_LEGACY_FIXED_ROWS 36U
#define RMSNORM_LEGACY_FIXED_ELEMENTS (RMSNORM_LEGACY_FIXED_ROWS * FPGA_HIDDEN_SIZE)
#define RMSNORM_LEGACY_INPUT_BYTES (RMSNORM_LEGACY_FIXED_ELEMENTS * FPGA_BF16_BYTES)
#define RMSNORM_LEGACY_OUTPUT_BYTES (RMSNORM_LEGACY_FIXED_ELEMENTS * FPGA_BF16_BYTES)

static XRmsnorm_layer0_prefill g_rmsnorm_ip;
static int g_rmsnorm_ready = 0;

static fpga_status_t rmsnorm_init_once(void)
{
    int status;
    if (g_rmsnorm_ready != 0) {
        return FPGA_STATUS_OK;
    }
    status = XRmsnorm_layer0_prefill_Initialize(&g_rmsnorm_ip, RMSNORM_DEVICE_ID);
    if (status != XST_SUCCESS) {
        return FPGA_STATUS_IP_NOT_READY;
    }
    g_rmsnorm_ready = 1;
    xil_printf(
        "[RMSNorm] legacy driver active base=0x%08lx device=%lu\r\n",
        (unsigned long)g_rmsnorm_ip.Control_BaseAddress,
        (unsigned long)RMSNORM_DEVICE_ID);
    return FPGA_STATUS_OK;
}
#endif

fpga_status_t op_rmsnorm_run(
    const fpga_buffer_t *input,
    const fpga_buffer_t *weight,
    const fpga_buffer_t *output,
    const rmsnorm_params_t *params)
{
#if defined(HAVE_QWEN25_RMSNORM_BF16_DRIVER) || defined(XILINX_STANDALONE)
    fpga_status_t init_status;
    uint32_t polls = 0U;
#endif

    if (input == 0 || weight == 0 || output == 0 || params == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (params->row_count == 0U || params->hidden_size != FPGA_HIDDEN_SIZE) {
        return FPGA_STATUS_BAD_REQUEST;
    }
#if !defined(HAVE_QWEN25_RMSNORM_BF16_DRIVER) && defined(XILINX_STANDALONE)
    if (params->row_count > RMSNORM_LEGACY_FIXED_ROWS ||
        input->bytes > RMSNORM_LEGACY_INPUT_BYTES ||
        output->bytes > RMSNORM_LEGACY_OUTPUT_BYTES) {
        return FPGA_STATUS_BAD_REQUEST;
    }
#endif

#if defined(HAVE_QWEN25_RMSNORM_BF16_DRIVER)
    init_status = rmsnorm_init_once();
    if (init_status != FPGA_STATUS_OK) {
        return init_status;
    }

    fpga_flush_buffer(input);
    fpga_flush_buffer(weight);
    fpga_flush_buffer(output);

#ifdef XILINX_STANDALONE
    xil_printf(
        "[RMSNorm] start rows=%lu input=%lu weight=%lu out=%lu eps=0x%08lx\r\n",
        (unsigned long)params->row_count,
        (unsigned long)input->bytes,
        (unsigned long)weight->bytes,
        (unsigned long)output->bytes,
        (unsigned long)params->eps_bits);
    xil_printf(
        "[RMSNorm] addr input=0x%08lx weight=0x%08lx out=0x%08lx\r\n",
        (unsigned long)(uintptr_t)input->addr,
        (unsigned long)(uintptr_t)weight->addr,
        (unsigned long)(uintptr_t)output->addr);
#endif

    XQwen25_rmsnorm_bf16_Set_input_r(&g_rmsnorm_ip, (uint64_t)(uintptr_t)input->addr);
    XQwen25_rmsnorm_bf16_Set_weight(&g_rmsnorm_ip, (uint64_t)(uintptr_t)weight->addr);
    XQwen25_rmsnorm_bf16_Set_output_r(&g_rmsnorm_ip, (uint64_t)(uintptr_t)output->addr);
    XQwen25_rmsnorm_bf16_Set_row_count(&g_rmsnorm_ip, params->row_count);
    XQwen25_rmsnorm_bf16_Set_eps(&g_rmsnorm_ip, params->eps_bits);

    XQwen25_rmsnorm_bf16_Start(&g_rmsnorm_ip);
    while (!XQwen25_rmsnorm_bf16_IsDone(&g_rmsnorm_ip)) {
        ++polls;
        if ((polls % RMSNORM_IP_PROGRESS_POLLS) == 0U) {
            xil_printf(
                "[RMSNorm] polling ctrl=0x%08lx polls=%lu\r\n",
                (unsigned long)Xil_In32((uint32_t)g_rmsnorm_ip.Control_BaseAddress + RMSNORM_CTRL_AP_CTRL),
                (unsigned long)polls);
        }
        if (polls > RMSNORM_IP_TIMEOUT_POLLS) {
            xil_printf(
                "[RMSNorm] timeout ctrl=0x%08lx polls=%lu\r\n",
                (unsigned long)Xil_In32((uint32_t)g_rmsnorm_ip.Control_BaseAddress + RMSNORM_CTRL_AP_CTRL),
                (unsigned long)polls);
            return FPGA_STATUS_TIMEOUT;
        }
    }
    xil_printf(
        "[RMSNorm] done ctrl=0x%08lx polls=%lu\r\n",
        (unsigned long)Xil_In32((uint32_t)g_rmsnorm_ip.Control_BaseAddress + RMSNORM_CTRL_AP_CTRL),
        (unsigned long)polls);

    fpga_invalidate_buffer(output);
    return FPGA_STATUS_OK;
#elif defined(XILINX_STANDALONE)
    fpga_buffer_t fixed_input;
    fpga_buffer_t fixed_output;

    init_status = rmsnorm_init_once();
    if (init_status != FPGA_STATUS_OK) {
        return init_status;
    }

    memset((uint8_t *)input->addr + input->bytes, 0, RMSNORM_LEGACY_INPUT_BYTES - input->bytes);
    fixed_input.addr = input->addr;
    fixed_input.bytes = RMSNORM_LEGACY_INPUT_BYTES;
    fixed_output.addr = output->addr;
    fixed_output.bytes = RMSNORM_LEGACY_OUTPUT_BYTES;
    fpga_flush_buffer(&fixed_input);
    fpga_flush_buffer(weight);
    fpga_flush_buffer(&fixed_output);

    xil_printf(
        "[RMSNorm] start rows=%lu fixed_rows=%lu input=%lu fixed_input=%lu weight=%lu out=%lu eps=0x%08lx\r\n",
        (unsigned long)params->row_count,
        (unsigned long)RMSNORM_LEGACY_FIXED_ROWS,
        (unsigned long)input->bytes,
        (unsigned long)fixed_input.bytes,
        (unsigned long)weight->bytes,
        (unsigned long)fixed_output.bytes,
        (unsigned long)params->eps_bits);
    xil_printf(
        "[RMSNorm] addr input=0x%08lx weight=0x%08lx out=0x%08lx\r\n",
        (unsigned long)(uintptr_t)input->addr,
        (unsigned long)(uintptr_t)weight->addr,
        (unsigned long)(uintptr_t)output->addr);

    XRmsnorm_layer0_prefill_Set_input_r(&g_rmsnorm_ip, (uint64_t)(uintptr_t)input->addr);
    XRmsnorm_layer0_prefill_Set_weight(&g_rmsnorm_ip, (uint64_t)(uintptr_t)weight->addr);
    XRmsnorm_layer0_prefill_Set_output_r(&g_rmsnorm_ip, (uint64_t)(uintptr_t)output->addr);
    XRmsnorm_layer0_prefill_Set_eps(&g_rmsnorm_ip, params->eps_bits);

    XRmsnorm_layer0_prefill_Start(&g_rmsnorm_ip);
    while (!XRmsnorm_layer0_prefill_IsDone(&g_rmsnorm_ip)) {
        ++polls;
        if ((polls % RMSNORM_IP_PROGRESS_POLLS) == 0U) {
            xil_printf(
                "[RMSNorm] polling ctrl=0x%08lx polls=%lu\r\n",
                (unsigned long)XRmsnorm_layer0_prefill_ReadReg(
                    g_rmsnorm_ip.Control_BaseAddress,
                    RMSNORM_CTRL_AP_CTRL),
                (unsigned long)polls);
        }
        if (polls > RMSNORM_IP_TIMEOUT_POLLS) {
            xil_printf(
                "[RMSNorm] timeout ctrl=0x%08lx polls=%lu\r\n",
                (unsigned long)XRmsnorm_layer0_prefill_ReadReg(
                    g_rmsnorm_ip.Control_BaseAddress,
                    RMSNORM_CTRL_AP_CTRL),
                (unsigned long)polls);
            return FPGA_STATUS_TIMEOUT;
        }
    }
    xil_printf(
        "[RMSNorm] done ctrl=0x%08lx polls=%lu\r\n",
        (unsigned long)XRmsnorm_layer0_prefill_ReadReg(
            g_rmsnorm_ip.Control_BaseAddress,
            RMSNORM_CTRL_AP_CTRL),
        (unsigned long)polls);

    fpga_invalidate_buffer(&fixed_output);
    return FPGA_STATUS_OK;
#else
    return FPGA_STATUS_UNSUPPORTED;
#endif
}
