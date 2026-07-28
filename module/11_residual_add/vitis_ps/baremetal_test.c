#include "xattention_residual_add.h"
#include "xil_cache.h"
#include "xil_printf.h"
#include "xparameters.h"
#include "xstatus.h"
#include "xtime_l.h"

#define HIDDEN_SIZE 896U
#define MAX_T 36U
#define MAX_ELEMENTS (MAX_T * HIDDEN_SIZE)
#define HW_TIMEOUT_SECONDS 5U

static u16 residual[MAX_ELEMENTS] __attribute__((aligned(64)));
static u16 attention[MAX_ELEMENTS] __attribute__((aligned(64)));
static u16 output[MAX_ELEMENTS] __attribute__((aligned(64)));
static u16 expected[MAX_ELEMENTS] __attribute__((aligned(64)));

volatile u32 g_m11_test_result = 0x494E4954U;
volatile u32 g_m11_last_t;
volatile u32 g_m11_mismatch_count = 0xFFFFFFFFU;
volatile u32 g_m11_hw_time_us;

__attribute__((noinline)) void m11_test_finished(void)
{
    __asm__ volatile("nop");
}

static float bf16_to_float(u16 value)
{
    union {
        float f;
        u32 u;
    } bits;
    bits.u = ((u32)value) << 16;
    return bits.f;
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

static void prepare_vectors(u32 count)
{
    u32 index;
    for (index = 0; index < count; ++index) {
        residual[index] = float_to_bf16(
            (float)((s32)(index % 257U) - 128) * 0.25f);
        attention[index] = float_to_bf16(
            (float)((s32)(index % 127U) - 63) * 0.125f);
        expected[index] = float_to_bf16(
            bf16_to_float(residual[index]) +
            bf16_to_float(attention[index]));
        output[index] = float_to_bf16(12345.0f);
    }
}

static int run_case(XAttention_residual_add *ip, u32 token_count)
{
    const u32 element_count = token_count * HIDDEN_SIZE;
    const u32 byte_count = element_count * (u32)sizeof(u16);
    const XTime timeout_ticks =
        (XTime)HW_TIMEOUT_SECONDS * COUNTS_PER_SECOND;
    XTime start;
    XTime finish;
    u32 index;
    u32 mismatches = 0U;

    g_m11_last_t = token_count;
    g_m11_mismatch_count = 0xFFFFFFFFU;
    g_m11_hw_time_us = 0U;
    prepare_vectors(element_count);

    Xil_DCacheFlushRange((INTPTR)residual, byte_count);
    Xil_DCacheFlushRange((INTPTR)attention, byte_count);
    Xil_DCacheFlushRange((INTPTR)output, byte_count);

    XAttention_residual_add_Set_residual(ip, (u64)(UINTPTR)residual);
    XAttention_residual_add_Set_attention(ip, (u64)(UINTPTR)attention);
    XAttention_residual_add_Set_output_r(ip, (u64)(UINTPTR)output);
    XAttention_residual_add_Set_T(ip, token_count);

    XTime_GetTime(&start);
    XAttention_residual_add_Start(ip);
    while (!XAttention_residual_add_IsDone(ip)) {
        XTime now;
        XTime_GetTime(&now);
        if ((now - start) > timeout_ticks) {
            g_m11_test_result = 0x4641494CU;
            return XST_FAILURE;
        }
    }
    XTime_GetTime(&finish);
    Xil_DCacheInvalidateRange((INTPTR)output, byte_count);

    for (index = 0; index < element_count; ++index) {
        if (output[index] != expected[index]) {
            ++mismatches;
        }
    }

    g_m11_mismatch_count = mismatches;
    g_m11_hw_time_us = (u32)(
        ((u64)(finish - start) * 1000000ULL) /
        (u64)COUNTS_PER_SECOND);
    return mismatches == 0U ? XST_SUCCESS : XST_FAILURE;
}

int main(void)
{
    XAttention_residual_add ip;
    int status;

    g_m11_test_result = 0x52554E4EU;
    status = XAttention_residual_add_Initialize(
        &ip, XPAR_ATTENTION_RESIDUAL_A_0_DEVICE_ID);
    if (status == XST_SUCCESS) {
        status = run_case(&ip, 2U);
    }
    if (status == XST_SUCCESS) {
        status = run_case(&ip, 36U);
    }

    g_m11_test_result =
        status == XST_SUCCESS ? 0x50415353U : 0x4641494CU;
    xil_printf(
        "\r\nM11_BF16_RESULT=%s T=%lu mismatches=%lu hw_us=%lu\r\n",
        status == XST_SUCCESS ? "PASS" : "FAIL",
        (unsigned long)g_m11_last_t,
        (unsigned long)g_m11_mismatch_count,
        (unsigned long)g_m11_hw_time_us);
    m11_test_finished();
    for (;;) {
        __asm__ volatile("wfe");
    }
}
