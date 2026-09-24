// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
#ifndef XATTENTION_OUTPUT_PROJECTION_H
#define XATTENTION_OUTPUT_PROJECTION_H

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
#include "xattention_output_projection_hw.h"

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
} XAttention_output_projection_Config;
#endif

typedef struct {
    u64 Control_BaseAddress;
    u32 IsReady;
} XAttention_output_projection;

typedef u32 word_type;

/***************** Macros (Inline Functions) Definitions *********************/
#ifndef __linux__
#define XAttention_output_projection_WriteReg(BaseAddress, RegOffset, Data) \
    Xil_Out32((BaseAddress) + (RegOffset), (u32)(Data))
#define XAttention_output_projection_ReadReg(BaseAddress, RegOffset) \
    Xil_In32((BaseAddress) + (RegOffset))
#else
#define XAttention_output_projection_WriteReg(BaseAddress, RegOffset, Data) \
    *(volatile u32*)((BaseAddress) + (RegOffset)) = (u32)(Data)
#define XAttention_output_projection_ReadReg(BaseAddress, RegOffset) \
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
int XAttention_output_projection_Initialize(XAttention_output_projection *InstancePtr, u16 DeviceId);
XAttention_output_projection_Config* XAttention_output_projection_LookupConfig(u16 DeviceId);
int XAttention_output_projection_CfgInitialize(XAttention_output_projection *InstancePtr, XAttention_output_projection_Config *ConfigPtr);
#else
int XAttention_output_projection_Initialize(XAttention_output_projection *InstancePtr, const char* InstanceName);
int XAttention_output_projection_Release(XAttention_output_projection *InstancePtr);
#endif

void XAttention_output_projection_Start(XAttention_output_projection *InstancePtr);
u32 XAttention_output_projection_IsDone(XAttention_output_projection *InstancePtr);
u32 XAttention_output_projection_IsIdle(XAttention_output_projection *InstancePtr);
u32 XAttention_output_projection_IsReady(XAttention_output_projection *InstancePtr);
void XAttention_output_projection_EnableAutoRestart(XAttention_output_projection *InstancePtr);
void XAttention_output_projection_DisableAutoRestart(XAttention_output_projection *InstancePtr);

void XAttention_output_projection_Set_x(XAttention_output_projection *InstancePtr, u64 Data);
u64 XAttention_output_projection_Get_x(XAttention_output_projection *InstancePtr);
void XAttention_output_projection_Set_weight(XAttention_output_projection *InstancePtr, u64 Data);
u64 XAttention_output_projection_Get_weight(XAttention_output_projection *InstancePtr);
void XAttention_output_projection_Set_y(XAttention_output_projection *InstancePtr, u64 Data);
u64 XAttention_output_projection_Get_y(XAttention_output_projection *InstancePtr);
void XAttention_output_projection_Set_T(XAttention_output_projection *InstancePtr, u32 Data);
u32 XAttention_output_projection_Get_T(XAttention_output_projection *InstancePtr);

void XAttention_output_projection_InterruptGlobalEnable(XAttention_output_projection *InstancePtr);
void XAttention_output_projection_InterruptGlobalDisable(XAttention_output_projection *InstancePtr);
void XAttention_output_projection_InterruptEnable(XAttention_output_projection *InstancePtr, u32 Mask);
void XAttention_output_projection_InterruptDisable(XAttention_output_projection *InstancePtr, u32 Mask);
void XAttention_output_projection_InterruptClear(XAttention_output_projection *InstancePtr, u32 Mask);
u32 XAttention_output_projection_InterruptGetEnabled(XAttention_output_projection *InstancePtr);
u32 XAttention_output_projection_InterruptGetStatus(XAttention_output_projection *InstancePtr);

#ifdef __cplusplus
}
#endif

#endif
