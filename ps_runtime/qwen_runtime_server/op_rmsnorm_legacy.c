#include "op_rmsnorm_legacy.h"

#include <string.h>

#include "xil_cache.h"
#include "xil_printf.h"
#include "xparameters.h"
#include "xrmsnorm_layer0_prefill.h"
#include "xstatus.h"
#include "xtime_l.h"

#ifndef RMSNORM_DEVICE_ID
#if defined(XPAR_XRMSNORM_LAYER0_PREFILL_0_DEVICE_ID)
#define RMSNORM_DEVICE_ID XPAR_XRMSNORM_LAYER0_PREFILL_0_DEVICE_ID
#elif defined(XPAR_RMSNORM_LAYER0_PREFILL_0_DEVICE_ID)
#define RMSNORM_DEVICE_ID XPAR_RMSNORM_LAYER0_PREFILL_0_DEVICE_ID
#else
#error "Cannot find RMSNorm HLS IP device ID macro in xparameters.h"
#endif
#endif

#define RMSNORM_LEGACY_IP_TIMEOUT_POLLS 100000000U

static XRmsnorm_layer0_prefill rms_ip;
static int rms_ip_ready = 0;
static uint16_t input_buf[RMSNORM_LEGACY_FIXED_ELEMENTS] __attribute__((aligned(64)));
static uint16_t weight_buf[RMSNORM_LEGACY_HIDDEN_SIZE] __attribute__((aligned(64)));
static uint16_t output_buf[RMSNORM_LEGACY_FIXED_ELEMENTS] __attribute__((aligned(64)));

static uint32_t ticks_to_us32(XTime ticks)
{
    const uint64_t us = ((uint64_t)ticks * 1000000ULL) / (uint64_t)COUNTS_PER_SECOND;
    return us > 0xFFFFFFFFULL ? 0xFFFFFFFFU : (uint32_t)us;
}

int op_rmsnorm_legacy_init(void)
{
    const int status = XRmsnorm_layer0_prefill_Initialize(&rms_ip, RMSNORM_DEVICE_ID);
    if (status != XST_SUCCESS) {
        xil_printf("ERROR: RMSNorm IP init failed: %d\r\n", status);
        return -1;
    }
    rms_ip_ready = 1;
    return 0;
}

int op_rmsnorm_legacy_run(
    uint32_t row_count,
    uint32_t eps_bits,
    const uint8_t *input_payload,
    const uint8_t *weight_payload,
    const uint8_t **output_payload,
    uint32_t *output_bytes,
    uint32_t *hw_time_us,
    uint32_t *total_time_us)
{
    XTime total_start;
    XTime total_end;
    XTime hw_start;
    XTime hw_end;
    uint32_t polls = 0U;
    const uint32_t active_input_bytes = row_count * RMSNORM_LEGACY_HIDDEN_SIZE * RMSNORM_LEGACY_ELEMENT_BYTES;

    if (!rms_ip_ready) {
        return -1;
    }

    XTime_GetTime(&total_start);
    memset(input_buf, 0, RMSNORM_LEGACY_INPUT_BYTES);
    memset(output_buf, 0, RMSNORM_LEGACY_OUTPUT_BYTES);
    memcpy(input_buf, input_payload, active_input_bytes);
    memcpy(weight_buf, weight_payload, RMSNORM_LEGACY_WEIGHT_BYTES);

    Xil_DCacheFlushRange((UINTPTR)input_buf, RMSNORM_LEGACY_INPUT_BYTES);
    Xil_DCacheFlushRange((UINTPTR)weight_buf, RMSNORM_LEGACY_WEIGHT_BYTES);
    Xil_DCacheFlushRange((UINTPTR)output_buf, RMSNORM_LEGACY_OUTPUT_BYTES);

    XRmsnorm_layer0_prefill_Set_input_r(&rms_ip, (uint64_t)(UINTPTR)input_buf);
    XRmsnorm_layer0_prefill_Set_weight(&rms_ip, (uint64_t)(UINTPTR)weight_buf);
    XRmsnorm_layer0_prefill_Set_output_r(&rms_ip, (uint64_t)(UINTPTR)output_buf);
    XRmsnorm_layer0_prefill_Set_eps(&rms_ip, eps_bits);

    XTime_GetTime(&hw_start);
    XRmsnorm_layer0_prefill_Start(&rms_ip);
    while (!XRmsnorm_layer0_prefill_IsDone(&rms_ip)) {
        ++polls;
        if (polls > RMSNORM_LEGACY_IP_TIMEOUT_POLLS) {
            return -2;
        }
    }
    XTime_GetTime(&hw_end);

    Xil_DCacheInvalidateRange((UINTPTR)output_buf, RMSNORM_LEGACY_OUTPUT_BYTES);
    XTime_GetTime(&total_end);

    *output_payload = (const uint8_t *)output_buf;
    *output_bytes = active_input_bytes;
    *hw_time_us = ticks_to_us32(hw_end - hw_start);
    *total_time_us = ticks_to_us32(total_end - total_start);
    return 0;
}
