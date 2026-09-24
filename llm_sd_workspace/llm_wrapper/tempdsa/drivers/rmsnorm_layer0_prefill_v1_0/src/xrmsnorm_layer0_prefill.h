// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
#ifndef XRMSNORM_LAYER0_PREFILL_H
#define XRMSNORM_LAYER0_PREFILL_H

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
#include "xrmsnorm_layer0_prefill_hw.h"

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
} XRmsnorm_layer0_prefill_Config;
#endif

typedef struct {
    u64 Control_BaseAddress;
    u32 IsReady;
} XRmsnorm_layer0_prefill;

typedef u32 word_type;

/***************** Macros (Inline Functions) Definitions *********************/
#ifndef __linux__
#define XRmsnorm_layer0_prefill_WriteReg(BaseAddress, RegOffset, Data) \
    Xil_Out32((BaseAddress) + (RegOffset), (u32)(Data))
#define XRmsnorm_layer0_prefill_ReadReg(BaseAddress, RegOffset) \
    Xil_In32((BaseAddress) + (RegOffset))
#else
#define XRmsnorm_layer0_prefill_WriteReg(BaseAddress, RegOffset, Data) \
    *(volatile u32*)((BaseAddress) + (RegOffset)) = (u32)(Data)
#define XRmsnorm_layer0_prefill_ReadReg(BaseAddress, RegOffset) \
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
int XRmsnorm_layer0_prefill_Initialize(XRmsnorm_layer0_prefill *InstancePtr, u16 DeviceId);
XRmsnorm_layer0_prefill_Config* XRmsnorm_layer0_prefill_LookupConfig(u16 DeviceId);
int XRmsnorm_layer0_prefill_CfgInitialize(XRmsnorm_layer0_prefill *InstancePtr, XRmsnorm_layer0_prefill_Config *ConfigPtr);
#else
int XRmsnorm_layer0_prefill_Initialize(XRmsnorm_layer0_prefill *InstancePtr, const char* InstanceName);
int XRmsnorm_layer0_prefill_Release(XRmsnorm_layer0_prefill *InstancePtr);
#endif

void XRmsnorm_layer0_prefill_Start(XRmsnorm_layer0_prefill *InstancePtr);
u32 XRmsnorm_layer0_prefill_IsDone(XRmsnorm_layer0_prefill *InstancePtr);
u32 XRmsnorm_layer0_prefill_IsIdle(XRmsnorm_layer0_prefill *InstancePtr);
u32 XRmsnorm_layer0_prefill_IsReady(XRmsnorm_layer0_prefill *InstancePtr);
void XRmsnorm_layer0_prefill_EnableAutoRestart(XRmsnorm_layer0_prefill *InstancePtr);
void XRmsnorm_layer0_prefill_DisableAutoRestart(XRmsnorm_layer0_prefill *InstancePtr);

void XRmsnorm_layer0_prefill_Set_input_r(XRmsnorm_layer0_prefill *InstancePtr, u64 Data);
u64 XRmsnorm_layer0_prefill_Get_input_r(XRmsnorm_layer0_prefill *InstancePtr);
void XRmsnorm_layer0_prefill_Set_weight(XRmsnorm_layer0_prefill *InstancePtr, u64 Data);
u64 XRmsnorm_layer0_prefill_Get_weight(XRmsnorm_layer0_prefill *InstancePtr);
void XRmsnorm_layer0_prefill_Set_output_r(XRmsnorm_layer0_prefill *InstancePtr, u64 Data);
u64 XRmsnorm_layer0_prefill_Get_output_r(XRmsnorm_layer0_prefill *InstancePtr);
void XRmsnorm_layer0_prefill_Set_eps(XRmsnorm_layer0_prefill *InstancePtr, u32 Data);
u32 XRmsnorm_layer0_prefill_Get_eps(XRmsnorm_layer0_prefill *InstancePtr);

void XRmsnorm_layer0_prefill_InterruptGlobalEnable(XRmsnorm_layer0_prefill *InstancePtr);
void XRmsnorm_layer0_prefill_InterruptGlobalDisable(XRmsnorm_layer0_prefill *InstancePtr);
void XRmsnorm_layer0_prefill_InterruptEnable(XRmsnorm_layer0_prefill *InstancePtr, u32 Mask);
void XRmsnorm_layer0_prefill_InterruptDisable(XRmsnorm_layer0_prefill *InstancePtr, u32 Mask);
void XRmsnorm_layer0_prefill_InterruptClear(XRmsnorm_layer0_prefill *InstancePtr, u32 Mask);
u32 XRmsnorm_layer0_prefill_InterruptGetEnabled(XRmsnorm_layer0_prefill *InstancePtr);
u32 XRmsnorm_layer0_prefill_InterruptGetStatus(XRmsnorm_layer0_prefill *InstancePtr);

#ifdef __cplusplus
}
#endif

#endif
