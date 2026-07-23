#include "op_rmsnorm.h"

#include "ip_registry.h"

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

#define RMSNORM_IP_TIMEOUT_POLLS 100000000U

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
    return FPGA_STATUS_OK;
}
#endif

fpga_status_t op_rmsnorm_run(
    const fpga_buffer_t *input,
    const fpga_buffer_t *weight,
    const fpga_buffer_t *output,
    const rmsnorm_params_t *params)
{
    const fpga_ip_entry_t *ip = fpga_ip_get(FPGA_IP_RMSNORM);
#if defined(HAVE_QWEN25_RMSNORM_BF16_DRIVER)
    fpga_status_t init_status;
    uint32_t polls = 0U;
#endif

    if (input == 0 || weight == 0 || output == 0 || params == 0) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    if (params->row_count == 0U || params->hidden_size != FPGA_HIDDEN_SIZE) {
        return FPGA_STATUS_BAD_REQUEST;
    }

#if !defined(HAVE_QWEN25_RMSNORM_BF16_DRIVER)
    if (ip == 0 || ip->available == 0U) {
        return FPGA_STATUS_UNSUPPORTED;
    }
#else
    (void)ip;
#endif

    fpga_flush_buffer(input);
    fpga_flush_buffer(weight);
    fpga_flush_buffer(output);

#if defined(HAVE_QWEN25_RMSNORM_BF16_DRIVER)
    init_status = rmsnorm_init_once();
    if (init_status != FPGA_STATUS_OK) {
        return init_status;
    }

    XQwen25_rmsnorm_bf16_Set_input_r(&g_rmsnorm_ip, (uint64_t)(uintptr_t)input->addr);
    XQwen25_rmsnorm_bf16_Set_weight(&g_rmsnorm_ip, (uint64_t)(uintptr_t)weight->addr);
    XQwen25_rmsnorm_bf16_Set_output_r(&g_rmsnorm_ip, (uint64_t)(uintptr_t)output->addr);
    XQwen25_rmsnorm_bf16_Set_row_count(&g_rmsnorm_ip, params->row_count);
    XQwen25_rmsnorm_bf16_Set_eps(&g_rmsnorm_ip, params->eps_bits);

    XQwen25_rmsnorm_bf16_Start(&g_rmsnorm_ip);
    while (!XQwen25_rmsnorm_bf16_IsDone(&g_rmsnorm_ip)) {
        ++polls;
        if (polls > RMSNORM_IP_TIMEOUT_POLLS) {
            return FPGA_STATUS_TIMEOUT;
        }
    }

    fpga_invalidate_buffer(output);
    return FPGA_STATUS_OK;
#else
    (void)params;
    fpga_invalidate_buffer(output);
    return FPGA_STATUS_UNSUPPORTED;
#endif
}
