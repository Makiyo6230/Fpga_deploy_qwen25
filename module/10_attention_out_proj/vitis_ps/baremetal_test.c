#include "xattention_output_projection.h"
#include "xil_cache.h"
#include "xil_printf.h"
#include "xparameters.h"
#include "xstatus.h"
#include "xtime_l.h"

#define HIDDEN_SIZE 896U
#define MAX_T 36U
#define MAX_ELEMENTS (MAX_T * HIDDEN_SIZE)
#define WEIGHT_ELEMENTS (HIDDEN_SIZE * HIDDEN_SIZE)
#define TIMEOUT_SECONDS 10U

static u16 input[MAX_ELEMENTS] __attribute__((aligned(64)));
static u16 weight[WEIGHT_ELEMENTS] __attribute__((aligned(64)));
static u16 output[MAX_ELEMENTS] __attribute__((aligned(64)));

volatile u32 g_m10_result = 0x494E4954U; /* INIT */
volatile u32 g_m10_last_t;
volatile u32 g_m10_mismatches = 0xFFFFFFFFU;
volatile u32 g_m10_hw_time_us;

__attribute__((noinline)) void m10_test_finished(void)
{
    __asm__ volatile("nop");
}

static u16 float_to_bf16(float value)
{
    union {
        float f;
        u32 u;
    } bits;
    bits.f = value;
    {
        const u32 lsb = (bits.u >> 16) & 1U;
        return (u16)((bits.u + 0x7FFFU + lsb) >> 16);
    }
}

static void prepare_weight(void)
{
    u32 index;
    for (index = 0; index < WEIGHT_ELEMENTS; ++index) {
        weight[index] = 0U;
    }
    for (index = 0; index < HIDDEN_SIZE; ++index) {
        weight[index * HIDDEN_SIZE + index] =
            float_to_bf16(1.0f);
    }
}

static void prepare_input(u32 count)
{
    u32 index;
    for (index = 0; index < count; ++index) {
        input[index] = float_to_bf16(
            (float)((s32)(index % 257U) - 128) * 0.125f);
        output[index] = float_to_bf16(12345.0f);
    }
}

static int run_case(XAttention_output_projection *ip, u32 token_count)
{
    const u32 count = token_count * HIDDEN_SIZE;
    const u32 io_bytes = count * (u32)sizeof(u16);
    const u32 weight_bytes = WEIGHT_ELEMENTS * (u32)sizeof(u16);
    const XTime timeout_ticks =
        (XTime)TIMEOUT_SECONDS * COUNTS_PER_SECOND;
    XTime started;
    XTime finished;
    u32 mismatch_count = 0U;
    u32 index;

    g_m10_last_t = token_count;
    g_m10_mismatches = 0xFFFFFFFFU;
    g_m10_hw_time_us = 0U;
    prepare_input(count);

    Xil_DCacheFlushRange((INTPTR)input, io_bytes);
    Xil_DCacheFlushRange((INTPTR)weight, weight_bytes);
    Xil_DCacheFlushRange((INTPTR)output, io_bytes);

    XAttention_output_projection_Set_x(ip, (u64)(UINTPTR)input);
    XAttention_output_projection_Set_weight(ip, (u64)(UINTPTR)weight);
    XAttention_output_projection_Set_y(ip, (u64)(UINTPTR)output);
    XAttention_output_projection_Set_T(ip, token_count);

    XTime_GetTime(&started);
    XAttention_output_projection_Start(ip);
    while (!XAttention_output_projection_IsDone(ip)) {
        XTime now;
        XTime_GetTime(&now);
        if ((now - started) > timeout_ticks) {
            g_m10_result = 0x4641494CU; /* FAIL */
            return XST_FAILURE;
        }
    }
    XTime_GetTime(&finished);
    Xil_DCacheInvalidateRange((INTPTR)output, io_bytes);

    for (index = 0; index < count; ++index) {
        if (output[index] != input[index]) {
            ++mismatch_count;
        }
    }

    g_m10_mismatches = mismatch_count;
    g_m10_hw_time_us = (u32)(
        ((u64)(finished - started) * 1000000ULL) /
        (u64)COUNTS_PER_SECOND);
    return mismatch_count == 0U ? XST_SUCCESS : XST_FAILURE;
}

int main(void)
{
    XAttention_output_projection ip;
    int status;

    g_m10_result = 0x52554E4EU; /* RUNN */
    prepare_weight();
    status = XAttention_output_projection_Initialize(
        &ip, XPAR_ATTENTION_OUTPUT_PROJECTION_0_DEVICE_ID);
    if (status == XST_SUCCESS) {
        status = run_case(&ip, 2U);
    }
    if (status == XST_SUCCESS) {
        status = run_case(&ip, 36U);
    }

    g_m10_result =
        status == XST_SUCCESS ? 0x50415353U : 0x4641494CU;
    xil_printf(
        "\r\nM10_RESULT=%s T=%lu mismatches=%lu hw_us=%lu\r\n",
        status == XST_SUCCESS ? "PASS" : "FAIL",
        (unsigned long)g_m10_last_t,
        (unsigned long)g_m10_mismatches,
        (unsigned long)g_m10_hw_time_us);
    m10_test_finished();
    for (;;) {
        __asm__ volatile("wfe");
    }
}
