// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
#ifndef XQKV_PROJ_H
#define XQKV_PROJ_H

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
#include "xqkv_proj_hw.h"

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
} XQkv_proj_Config;
#endif

typedef struct {
    u64 Control_BaseAddress;
    u32 IsReady;
} XQkv_proj;

typedef u32 word_type;

/***************** Macros (Inline Functions) Definitions *********************/
#ifndef __linux__
#define XQkv_proj_WriteReg(BaseAddress, RegOffset, Data) \
    Xil_Out32((BaseAddress) + (RegOffset), (u32)(Data))
#define XQkv_proj_ReadReg(BaseAddress, RegOffset) \
    Xil_In32((BaseAddress) + (RegOffset))
#else
#define XQkv_proj_WriteReg(BaseAddress, RegOffset, Data) \
    *(volatile u32*)((BaseAddress) + (RegOffset)) = (u32)(Data)
#define XQkv_proj_ReadReg(BaseAddress, RegOffset) \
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
int XQkv_proj_Initialize(XQkv_proj *InstancePtr, u16 DeviceId);
XQkv_proj_Config* XQkv_proj_LookupConfig(u16 DeviceId);
int XQkv_proj_CfgInitialize(XQkv_proj *InstancePtr, XQkv_proj_Config *ConfigPtr);
#else
int XQkv_proj_Initialize(XQkv_proj *InstancePtr, const char* InstanceName);
int XQkv_proj_Release(XQkv_proj *InstancePtr);
#endif

void XQkv_proj_Start(XQkv_proj *InstancePtr);
u32 XQkv_proj_IsDone(XQkv_proj *InstancePtr);
u32 XQkv_proj_IsIdle(XQkv_proj *InstancePtr);
u32 XQkv_proj_IsReady(XQkv_proj *InstancePtr);
void XQkv_proj_EnableAutoRestart(XQkv_proj *InstancePtr);
void XQkv_proj_DisableAutoRestart(XQkv_proj *InstancePtr);

void XQkv_proj_Set_x(XQkv_proj *InstancePtr, u64 Data);
u64 XQkv_proj_Get_x(XQkv_proj *InstancePtr);
void XQkv_proj_Set_Wq(XQkv_proj *InstancePtr, u64 Data);
u64 XQkv_proj_Get_Wq(XQkv_proj *InstancePtr);
void XQkv_proj_Set_bq(XQkv_proj *InstancePtr, u64 Data);
u64 XQkv_proj_Get_bq(XQkv_proj *InstancePtr);
void XQkv_proj_Set_Wk(XQkv_proj *InstancePtr, u64 Data);
u64 XQkv_proj_Get_Wk(XQkv_proj *InstancePtr);
void XQkv_proj_Set_bk(XQkv_proj *InstancePtr, u64 Data);
u64 XQkv_proj_Get_bk(XQkv_proj *InstancePtr);
void XQkv_proj_Set_Wv(XQkv_proj *InstancePtr, u64 Data);
u64 XQkv_proj_Get_Wv(XQkv_proj *InstancePtr);
void XQkv_proj_Set_bv(XQkv_proj *InstancePtr, u64 Data);
u64 XQkv_proj_Get_bv(XQkv_proj *InstancePtr);
void XQkv_proj_Set_q(XQkv_proj *InstancePtr, u64 Data);
u64 XQkv_proj_Get_q(XQkv_proj *InstancePtr);
void XQkv_proj_Set_k(XQkv_proj *InstancePtr, u64 Data);
u64 XQkv_proj_Get_k(XQkv_proj *InstancePtr);
void XQkv_proj_Set_v(XQkv_proj *InstancePtr, u64 Data);
u64 XQkv_proj_Get_v(XQkv_proj *InstancePtr);
void XQkv_proj_Set_T(XQkv_proj *InstancePtr, u32 Data);
u32 XQkv_proj_Get_T(XQkv_proj *InstancePtr);

void XQkv_proj_InterruptGlobalEnable(XQkv_proj *InstancePtr);
void XQkv_proj_InterruptGlobalDisable(XQkv_proj *InstancePtr);
void XQkv_proj_InterruptEnable(XQkv_proj *InstancePtr, u32 Mask);
void XQkv_proj_InterruptDisable(XQkv_proj *InstancePtr, u32 Mask);
void XQkv_proj_InterruptClear(XQkv_proj *InstancePtr, u32 Mask);
u32 XQkv_proj_InterruptGetEnabled(XQkv_proj *InstancePtr);
u32 XQkv_proj_InterruptGetStatus(XQkv_proj *InstancePtr);

#ifdef __cplusplus
}
#endif

#endif
