// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
#ifndef XQWEN25_ATTN_BF16_H
#define XQWEN25_ATTN_BF16_H

#ifdef __cplusplus
extern "C" {
#endif

/***************************** Include Files *********************************/
#ifndef __linux__
#include "xil_types.h"
#include "xil_assert.h"
#include "xstatus.h"
#include "xil_io.h"
#else
#include <stdint.h>
#include <assert.h>
#include <dirent.h>
#include <fcntl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/mman.h>
#include <unistd.h>
#include <stddef.h>
#endif
#include "xqwen25_attn_bf16_hw.h"

/**************************** Type Definitions ******************************/
#ifdef __linux__
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef uint64_t u64;
#else
typedef struct {
    u16 DeviceId;
    u32 Control_BaseAddress;
} XQwen25_attn_bf16_Config;
#endif

typedef struct {
    u64 Control_BaseAddress;
    u32 IsReady;
} XQwen25_attn_bf16;

typedef u32 word_type;

/***************** Macros (Inline Functions) Definitions *********************/
#ifndef __linux__
#define XQwen25_attn_bf16_WriteReg(BaseAddress, RegOffset, Data) \
    Xil_Out32((BaseAddress) + (RegOffset), (u32)(Data))
#define XQwen25_attn_bf16_ReadReg(BaseAddress, RegOffset) \
    Xil_In32((BaseAddress) + (RegOffset))
#else
#define XQwen25_attn_bf16_WriteReg(BaseAddress, RegOffset, Data) \
    *(volatile u32*)((BaseAddress) + (RegOffset)) = (u32)(Data)
#define XQwen25_attn_bf16_ReadReg(BaseAddress, RegOffset) \
    *(volatile u32*)((BaseAddress) + (RegOffset))

#define Xil_AssertVoid(expr)    assert(expr)
#define Xil_AssertNonvoid(expr) assert(expr)

#define XST_SUCCESS             0
#define XST_DEVICE_NOT_FOUND    2
#define XST_OPEN_DEVICE_FAILED  3
#define XIL_COMPONENT_IS_READY  1
#endif

/************************** Function Prototypes *****************************/
#ifndef __linux__
int XQwen25_attn_bf16_Initialize(XQwen25_attn_bf16 *InstancePtr, u16 DeviceId);
XQwen25_attn_bf16_Config* XQwen25_attn_bf16_LookupConfig(u16 DeviceId);
int XQwen25_attn_bf16_CfgInitialize(XQwen25_attn_bf16 *InstancePtr, XQwen25_attn_bf16_Config *ConfigPtr);
#else
int XQwen25_attn_bf16_Initialize(XQwen25_attn_bf16 *InstancePtr, const char* InstanceName);
int XQwen25_attn_bf16_Release(XQwen25_attn_bf16 *InstancePtr);
#endif

void XQwen25_attn_bf16_Start(XQwen25_attn_bf16 *InstancePtr);
u32 XQwen25_attn_bf16_IsDone(XQwen25_attn_bf16 *InstancePtr);
u32 XQwen25_attn_bf16_IsIdle(XQwen25_attn_bf16 *InstancePtr);
u32 XQwen25_attn_bf16_IsReady(XQwen25_attn_bf16 *InstancePtr);
void XQwen25_attn_bf16_EnableAutoRestart(XQwen25_attn_bf16 *InstancePtr);
void XQwen25_attn_bf16_DisableAutoRestart(XQwen25_attn_bf16 *InstancePtr);

void XQwen25_attn_bf16_Set_in_q(XQwen25_attn_bf16 *InstancePtr, u64 Data);
u64 XQwen25_attn_bf16_Get_in_q(XQwen25_attn_bf16 *InstancePtr);
void XQwen25_attn_bf16_Set_in_k(XQwen25_attn_bf16 *InstancePtr, u64 Data);
u64 XQwen25_attn_bf16_Get_in_k(XQwen25_attn_bf16 *InstancePtr);
void XQwen25_attn_bf16_Set_in_v(XQwen25_attn_bf16 *InstancePtr, u64 Data);
u64 XQwen25_attn_bf16_Get_in_v(XQwen25_attn_bf16 *InstancePtr);
void XQwen25_attn_bf16_Set_attn_output(XQwen25_attn_bf16 *InstancePtr, u64 Data);
u64 XQwen25_attn_bf16_Get_attn_output(XQwen25_attn_bf16 *InstancePtr);
void XQwen25_attn_bf16_Set_attn_weights(XQwen25_attn_bf16 *InstancePtr, u64 Data);
u64 XQwen25_attn_bf16_Get_attn_weights(XQwen25_attn_bf16 *InstancePtr);
void XQwen25_attn_bf16_Set_B(XQwen25_attn_bf16 *InstancePtr, u32 Data);
u32 XQwen25_attn_bf16_Get_B(XQwen25_attn_bf16 *InstancePtr);
void XQwen25_attn_bf16_Set_T(XQwen25_attn_bf16 *InstancePtr, u32 Data);
u32 XQwen25_attn_bf16_Get_T(XQwen25_attn_bf16 *InstancePtr);
void XQwen25_attn_bf16_Set_CL(XQwen25_attn_bf16 *InstancePtr, u32 Data);
u32 XQwen25_attn_bf16_Get_CL(XQwen25_attn_bf16 *InstancePtr);
void XQwen25_attn_bf16_Set_causal(XQwen25_attn_bf16 *InstancePtr, u32 Data);
u32 XQwen25_attn_bf16_Get_causal(XQwen25_attn_bf16 *InstancePtr);
void XQwen25_attn_bf16_Set_pl_k_cache(XQwen25_attn_bf16 *InstancePtr, u64 Data);
u64 XQwen25_attn_bf16_Get_pl_k_cache(XQwen25_attn_bf16 *InstancePtr);
void XQwen25_attn_bf16_Set_pl_v_cache(XQwen25_attn_bf16 *InstancePtr, u64 Data);
u64 XQwen25_attn_bf16_Get_pl_v_cache(XQwen25_attn_bf16 *InstancePtr);
void XQwen25_attn_bf16_Set_layer_id(XQwen25_attn_bf16 *InstancePtr, u32 Data);
u32 XQwen25_attn_bf16_Get_layer_id(XQwen25_attn_bf16 *InstancePtr);
void XQwen25_attn_bf16_Set_cache_stride(XQwen25_attn_bf16 *InstancePtr, u32 Data);
u32 XQwen25_attn_bf16_Get_cache_stride(XQwen25_attn_bf16 *InstancePtr);
void XQwen25_attn_bf16_Set_use_pl_kv(XQwen25_attn_bf16 *InstancePtr, u32 Data);
u32 XQwen25_attn_bf16_Get_use_pl_kv(XQwen25_attn_bf16 *InstancePtr);

void XQwen25_attn_bf16_InterruptGlobalEnable(XQwen25_attn_bf16 *InstancePtr);
void XQwen25_attn_bf16_InterruptGlobalDisable(XQwen25_attn_bf16 *InstancePtr);
void XQwen25_attn_bf16_InterruptEnable(XQwen25_attn_bf16 *InstancePtr, u32 Mask);
void XQwen25_attn_bf16_InterruptDisable(XQwen25_attn_bf16 *InstancePtr, u32 Mask);
void XQwen25_attn_bf16_InterruptClear(XQwen25_attn_bf16 *InstancePtr, u32 Mask);
u32 XQwen25_attn_bf16_InterruptGetEnabled(XQwen25_attn_bf16 *InstancePtr);
u32 XQwen25_attn_bf16_InterruptGetStatus(XQwen25_attn_bf16 *InstancePtr);

#ifdef __cplusplus
}
#endif

#endif
