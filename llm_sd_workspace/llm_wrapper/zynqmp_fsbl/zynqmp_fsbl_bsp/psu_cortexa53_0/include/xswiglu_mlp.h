// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
#ifndef XSWIGLU_MLP_H
#define XSWIGLU_MLP_H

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
#include "xswiglu_mlp_hw.h"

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
} XSwiglu_mlp_Config;
#endif

typedef struct {
    u64 Control_BaseAddress;
    u32 IsReady;
} XSwiglu_mlp;

typedef u32 word_type;

/***************** Macros (Inline Functions) Definitions *********************/
#ifndef __linux__
#define XSwiglu_mlp_WriteReg(BaseAddress, RegOffset, Data) \
    Xil_Out32((BaseAddress) + (RegOffset), (u32)(Data))
#define XSwiglu_mlp_ReadReg(BaseAddress, RegOffset) \
    Xil_In32((BaseAddress) + (RegOffset))
#else
#define XSwiglu_mlp_WriteReg(BaseAddress, RegOffset, Data) \
    *(volatile u32*)((BaseAddress) + (RegOffset)) = (u32)(Data)
#define XSwiglu_mlp_ReadReg(BaseAddress, RegOffset) \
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
int XSwiglu_mlp_Initialize(XSwiglu_mlp *InstancePtr, u16 DeviceId);
XSwiglu_mlp_Config* XSwiglu_mlp_LookupConfig(u16 DeviceId);
int XSwiglu_mlp_CfgInitialize(XSwiglu_mlp *InstancePtr, XSwiglu_mlp_Config *ConfigPtr);
#else
int XSwiglu_mlp_Initialize(XSwiglu_mlp *InstancePtr, const char* InstanceName);
int XSwiglu_mlp_Release(XSwiglu_mlp *InstancePtr);
#endif

void XSwiglu_mlp_Start(XSwiglu_mlp *InstancePtr);
u32 XSwiglu_mlp_IsDone(XSwiglu_mlp *InstancePtr);
u32 XSwiglu_mlp_IsIdle(XSwiglu_mlp *InstancePtr);
u32 XSwiglu_mlp_IsReady(XSwiglu_mlp *InstancePtr);
void XSwiglu_mlp_EnableAutoRestart(XSwiglu_mlp *InstancePtr);
void XSwiglu_mlp_DisableAutoRestart(XSwiglu_mlp *InstancePtr);

void XSwiglu_mlp_Set_x(XSwiglu_mlp *InstancePtr, u64 Data);
u64 XSwiglu_mlp_Get_x(XSwiglu_mlp *InstancePtr);
void XSwiglu_mlp_Set_w_gate(XSwiglu_mlp *InstancePtr, u64 Data);
u64 XSwiglu_mlp_Get_w_gate(XSwiglu_mlp *InstancePtr);
void XSwiglu_mlp_Set_w_up(XSwiglu_mlp *InstancePtr, u64 Data);
u64 XSwiglu_mlp_Get_w_up(XSwiglu_mlp *InstancePtr);
void XSwiglu_mlp_Set_w_down(XSwiglu_mlp *InstancePtr, u64 Data);
u64 XSwiglu_mlp_Get_w_down(XSwiglu_mlp *InstancePtr);
void XSwiglu_mlp_Set_out_r(XSwiglu_mlp *InstancePtr, u64 Data);
u64 XSwiglu_mlp_Get_out_r(XSwiglu_mlp *InstancePtr);

void XSwiglu_mlp_InterruptGlobalEnable(XSwiglu_mlp *InstancePtr);
void XSwiglu_mlp_InterruptGlobalDisable(XSwiglu_mlp *InstancePtr);
void XSwiglu_mlp_InterruptEnable(XSwiglu_mlp *InstancePtr, u32 Mask);
void XSwiglu_mlp_InterruptDisable(XSwiglu_mlp *InstancePtr, u32 Mask);
void XSwiglu_mlp_InterruptClear(XSwiglu_mlp *InstancePtr, u32 Mask);
u32 XSwiglu_mlp_InterruptGetEnabled(XSwiglu_mlp *InstancePtr);
u32 XSwiglu_mlp_InterruptGetStatus(XSwiglu_mlp *InstancePtr);

#ifdef __cplusplus
}
#endif

#endif
