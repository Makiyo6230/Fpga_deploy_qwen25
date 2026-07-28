// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
#ifndef XATTENTION_RESIDUAL_ADD_H
#define XATTENTION_RESIDUAL_ADD_H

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
#include "xattention_residual_add_hw.h"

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
} XAttention_residual_add_Config;
#endif

typedef struct {
    u64 Control_BaseAddress;
    u32 IsReady;
} XAttention_residual_add;

typedef u32 word_type;

/***************** Macros (Inline Functions) Definitions *********************/
#ifndef __linux__
#define XAttention_residual_add_WriteReg(BaseAddress, RegOffset, Data) \
    Xil_Out32((BaseAddress) + (RegOffset), (u32)(Data))
#define XAttention_residual_add_ReadReg(BaseAddress, RegOffset) \
    Xil_In32((BaseAddress) + (RegOffset))
#else
#define XAttention_residual_add_WriteReg(BaseAddress, RegOffset, Data) \
    *(volatile u32*)((BaseAddress) + (RegOffset)) = (u32)(Data)
#define XAttention_residual_add_ReadReg(BaseAddress, RegOffset) \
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
int XAttention_residual_add_Initialize(XAttention_residual_add *InstancePtr, u16 DeviceId);
XAttention_residual_add_Config* XAttention_residual_add_LookupConfig(u16 DeviceId);
int XAttention_residual_add_CfgInitialize(XAttention_residual_add *InstancePtr, XAttention_residual_add_Config *ConfigPtr);
#else
int XAttention_residual_add_Initialize(XAttention_residual_add *InstancePtr, const char* InstanceName);
int XAttention_residual_add_Release(XAttention_residual_add *InstancePtr);
#endif

void XAttention_residual_add_Start(XAttention_residual_add *InstancePtr);
u32 XAttention_residual_add_IsDone(XAttention_residual_add *InstancePtr);
u32 XAttention_residual_add_IsIdle(XAttention_residual_add *InstancePtr);
u32 XAttention_residual_add_IsReady(XAttention_residual_add *InstancePtr);
void XAttention_residual_add_EnableAutoRestart(XAttention_residual_add *InstancePtr);
void XAttention_residual_add_DisableAutoRestart(XAttention_residual_add *InstancePtr);

void XAttention_residual_add_Set_residual(XAttention_residual_add *InstancePtr, u64 Data);
u64 XAttention_residual_add_Get_residual(XAttention_residual_add *InstancePtr);
void XAttention_residual_add_Set_attention(XAttention_residual_add *InstancePtr, u64 Data);
u64 XAttention_residual_add_Get_attention(XAttention_residual_add *InstancePtr);
void XAttention_residual_add_Set_output_r(XAttention_residual_add *InstancePtr, u64 Data);
u64 XAttention_residual_add_Get_output_r(XAttention_residual_add *InstancePtr);
void XAttention_residual_add_Set_T(XAttention_residual_add *InstancePtr, u32 Data);
u32 XAttention_residual_add_Get_T(XAttention_residual_add *InstancePtr);

void XAttention_residual_add_InterruptGlobalEnable(XAttention_residual_add *InstancePtr);
void XAttention_residual_add_InterruptGlobalDisable(XAttention_residual_add *InstancePtr);
void XAttention_residual_add_InterruptEnable(XAttention_residual_add *InstancePtr, u32 Mask);
void XAttention_residual_add_InterruptDisable(XAttention_residual_add *InstancePtr, u32 Mask);
void XAttention_residual_add_InterruptClear(XAttention_residual_add *InstancePtr, u32 Mask);
u32 XAttention_residual_add_InterruptGetEnabled(XAttention_residual_add *InstancePtr);
u32 XAttention_residual_add_InterruptGetStatus(XAttention_residual_add *InstancePtr);

#ifdef __cplusplus
}
#endif

#endif
