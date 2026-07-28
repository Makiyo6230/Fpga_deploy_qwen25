#include "xil_cache.h"
#include "xil_printf.h"
#include "xparameters.h"
#include "xqkv_proj.h"
#include "xstatus.h"
#include "xtime_l.h"

#define HIDDEN_SIZE 896U
#define Q_OUT 896U
#define K_OUT 128U
#define V_OUT 128U
#define MAX_T 36U
#define MAX_X_ELEMENTS (MAX_T * HIDDEN_SIZE)
#define MAX_Q_ELEMENTS (MAX_T * Q_OUT)
#define MAX_K_ELEMENTS (MAX_T * K_OUT)
#define MAX_V_ELEMENTS (MAX_T * V_OUT)
#define WQ_ELEMENTS (Q_OUT * HIDDEN_SIZE)
#define WK_ELEMENTS (K_OUT * HIDDEN_SIZE)
#define WV_ELEMENTS (V_OUT * HIDDEN_SIZE)
#define TIMEOUT_SECONDS 15U

static u16 x[MAX_X_ELEMENTS] __attribute__((aligned(64)));
static u16 Wq[WQ_ELEMENTS] __attribute__((aligned(64)));
static u16 bq[Q_OUT] __attribute__((aligned(64)));
static u16 Wk[WK_ELEMENTS] __attribute__((aligned(64)));
static u16 bk[K_OUT] __attribute__((aligned(64)));
static u16 Wv[WV_ELEMENTS] __attribute__((aligned(64)));
static u16 bv[V_OUT] __attribute__((aligned(64)));
static u16 q[MAX_Q_ELEMENTS] __attribute__((aligned(64)));
static u16 k[MAX_K_ELEMENTS] __attribute__((aligned(64)));
static u16 v[MAX_V_ELEMENTS] __attribute__((aligned(64)));

volatile u32 g_m4_result = 0x494E4954U; /* INIT */
volatile u32 g_m4_last_t;
volatile u32 g_m4_q_mismatches = 0xFFFFFFFFU;
volatile u32 g_m4_k_mismatches = 0xFFFFFFFFU;
volatile u32 g_m4_v_mismatches = 0xFFFFFFFFU;
volatile u32 g_m4_hw_time_us;

__attribute__((noinline)) void m4_test_finished(void)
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

static void prepare_parameters(void)
{
    u32 index;

    for (index = 0; index < WQ_ELEMENTS; ++index) {
        Wq[index] = 0U;
    }
    for (index = 0; index < WK_ELEMENTS; ++index) {
        Wk[index] = 0U;
    }
    for (index = 0; index < WV_ELEMENTS; ++index) {
        Wv[index] = 0U;
    }
    for (index = 0; index < Q_OUT; ++index) {
        Wq[index * HIDDEN_SIZE + index] = float_to_bf16(1.0f);
        bq[index] = float_to_bf16(
            (float)((s32)(index % 17U) - 8) * 0.125f);
    }
    for (index = 0; index < K_OUT; ++index) {
        Wk[index * HIDDEN_SIZE + index] = float_to_bf16(1.0f);
        bk[index] = float_to_bf16(
            (float)((s32)(index % 13U) - 6) * 0.25f);
    }
    for (index = 0; index < V_OUT; ++index) {
        Wv[index * HIDDEN_SIZE + index] = float_to_bf16(1.0f);
        bv[index] = float_to_bf16(
            (float)((s32)(index % 11U) - 5) * 0.0625f);
    }
}

static void prepare_input_and_output(u32 token_count)
{
    const u32 x_count = token_count * HIDDEN_SIZE;
    const u32 q_count = token_count * Q_OUT;
    const u32 k_count = token_count * K_OUT;
    const u32 v_count = token_count * V_OUT;
    u32 index;

    for (index = 0; index < x_count; ++index) {
        x[index] = float_to_bf16(
            (float)((s32)(index % 257U) - 128) * 0.125f);
    }
    for (index = 0; index < q_count; ++index) {
        q[index] = float_to_bf16(12345.0f);
    }
    for (index = 0; index < k_count; ++index) {
        k[index] = float_to_bf16(12345.0f);
    }
    for (index = 0; index < v_count; ++index) {
        v[index] = float_to_bf16(12345.0f);
    }
}

static int run_case(XQkv_proj *ip, u32 token_count)
{
    const u32 x_bytes =
        token_count * HIDDEN_SIZE * (u32)sizeof(u16);
    const u32 q_bytes = token_count * Q_OUT * (u32)sizeof(u16);
    const u32 k_bytes = token_count * K_OUT * (u32)sizeof(u16);
    const u32 v_bytes = token_count * V_OUT * (u32)sizeof(u16);
    const XTime timeout_ticks =
        (XTime)TIMEOUT_SECONDS * COUNTS_PER_SECOND;
    XTime started;
    XTime finished;
    u32 t;
    u32 out;

    g_m4_last_t = token_count;
    g_m4_q_mismatches = 0U;
    g_m4_k_mismatches = 0U;
    g_m4_v_mismatches = 0U;
    g_m4_hw_time_us = 0U;
    prepare_input_and_output(token_count);

    Xil_DCacheFlushRange((INTPTR)x, x_bytes);
    Xil_DCacheFlushRange((INTPTR)Wq, sizeof(Wq));
    Xil_DCacheFlushRange((INTPTR)bq, sizeof(bq));
    Xil_DCacheFlushRange((INTPTR)Wk, sizeof(Wk));
    Xil_DCacheFlushRange((INTPTR)bk, sizeof(bk));
    Xil_DCacheFlushRange((INTPTR)Wv, sizeof(Wv));
    Xil_DCacheFlushRange((INTPTR)bv, sizeof(bv));
    Xil_DCacheFlushRange((INTPTR)q, q_bytes);
    Xil_DCacheFlushRange((INTPTR)k, k_bytes);
    Xil_DCacheFlushRange((INTPTR)v, v_bytes);

    XQkv_proj_Set_x(ip, (u64)(UINTPTR)x);
    XQkv_proj_Set_Wq(ip, (u64)(UINTPTR)Wq);
    XQkv_proj_Set_bq(ip, (u64)(UINTPTR)bq);
    XQkv_proj_Set_Wk(ip, (u64)(UINTPTR)Wk);
    XQkv_proj_Set_bk(ip, (u64)(UINTPTR)bk);
    XQkv_proj_Set_Wv(ip, (u64)(UINTPTR)Wv);
    XQkv_proj_Set_bv(ip, (u64)(UINTPTR)bv);
    XQkv_proj_Set_q(ip, (u64)(UINTPTR)q);
    XQkv_proj_Set_k(ip, (u64)(UINTPTR)k);
    XQkv_proj_Set_v(ip, (u64)(UINTPTR)v);
    XQkv_proj_Set_T(ip, token_count);

    XTime_GetTime(&started);
    XQkv_proj_Start(ip);
    while (!XQkv_proj_IsDone(ip)) {
        XTime now;
        XTime_GetTime(&now);
        if ((now - started) > timeout_ticks) {
            g_m4_result = 0x4641494CU;
            return XST_FAILURE;
        }
    }
    XTime_GetTime(&finished);

    Xil_DCacheInvalidateRange((INTPTR)q, q_bytes);
    Xil_DCacheInvalidateRange((INTPTR)k, k_bytes);
    Xil_DCacheInvalidateRange((INTPTR)v, v_bytes);

    for (t = 0; t < token_count; ++t) {
        for (out = 0; out < Q_OUT; ++out) {
            const u16 expected = float_to_bf16(
                bf16_to_float(x[t * HIDDEN_SIZE + out]) +
                bf16_to_float(bq[out]));
            if (q[t * Q_OUT + out] != expected) {
                ++g_m4_q_mismatches;
            }
        }
        for (out = 0; out < K_OUT; ++out) {
            const u16 expected = float_to_bf16(
                bf16_to_float(x[t * HIDDEN_SIZE + out]) +
                bf16_to_float(bk[out]));
            if (k[t * K_OUT + out] != expected) {
                ++g_m4_k_mismatches;
            }
        }
        for (out = 0; out < V_OUT; ++out) {
            const u16 expected = float_to_bf16(
                bf16_to_float(x[t * HIDDEN_SIZE + out]) +
                bf16_to_float(bv[out]));
            if (v[t * V_OUT + out] != expected) {
                ++g_m4_v_mismatches;
            }
        }
    }

    g_m4_hw_time_us = (u32)(
        ((u64)(finished - started) * 1000000ULL) /
        (u64)COUNTS_PER_SECOND);
    return (g_m4_q_mismatches == 0U &&
            g_m4_k_mismatches == 0U &&
            g_m4_v_mismatches == 0U)
               ? XST_SUCCESS
               : XST_FAILURE;
}

int main(void)
{
    XQkv_proj ip;
    int status;

    g_m4_result = 0x52554E4EU; /* RUNN */
    prepare_parameters();
    status = XQkv_proj_Initialize(&ip, XPAR_QKV_PROJ_0_DEVICE_ID);
    if (status == XST_SUCCESS) {
        status = run_case(&ip, 2U);
    }
    if (status == XST_SUCCESS) {
        status = run_case(&ip, 36U);
    }

    g_m4_result =
        status == XST_SUCCESS ? 0x50415353U : 0x4641494CU;
    xil_printf(
        "\r\nM4_RESULT=%s T=%lu q=%lu k=%lu v=%lu hw_us=%lu\r\n",
        status == XST_SUCCESS ? "PASS" : "FAIL",
        (unsigned long)g_m4_last_t,
        (unsigned long)g_m4_q_mismatches,
        (unsigned long)g_m4_k_mismatches,
        (unsigned long)g_m4_v_mismatches,
        (unsigned long)g_m4_hw_time_us);
    m4_test_finished();
    for (;;) {
        __asm__ volatile("wfe");
    }
}
