// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
#ifndef XM8_ATTN_D64_H
#define XM8_ATTN_D64_H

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
#include "xm8_attn_d64_hw.h"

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
} XM8_attn_d64_Config;
#endif

typedef struct {
    u64 Control_BaseAddress;
    u32 IsReady;
} XM8_attn_d64;

typedef u32 word_type;

/***************** Macros (Inline Functions) Definitions *********************/
#ifndef __linux__
#define XM8_attn_d64_WriteReg(BaseAddress, RegOffset, Data) \
    Xil_Out32((BaseAddress) + (RegOffset), (u32)(Data))
#define XM8_attn_d64_ReadReg(BaseAddress, RegOffset) \
    Xil_In32((BaseAddress) + (RegOffset))
#else
#define XM8_attn_d64_WriteReg(BaseAddress, RegOffset, Data) \
    *(volatile u32*)((BaseAddress) + (RegOffset)) = (u32)(Data)
#define XM8_attn_d64_ReadReg(BaseAddress, RegOffset) \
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
int XM8_attn_d64_Initialize(XM8_attn_d64 *InstancePtr, u16 DeviceId);
XM8_attn_d64_Config* XM8_attn_d64_LookupConfig(u16 DeviceId);
int XM8_attn_d64_CfgInitialize(XM8_attn_d64 *InstancePtr, XM8_attn_d64_Config *ConfigPtr);
#else
int XM8_attn_d64_Initialize(XM8_attn_d64 *InstancePtr, const char* InstanceName);
int XM8_attn_d64_Release(XM8_attn_d64 *InstancePtr);
#endif


void XM8_attn_d64_Set_attn_output(XM8_attn_d64 *InstancePtr, u64 Data);
u64 XM8_attn_d64_Get_attn_output(XM8_attn_d64 *InstancePtr);
void XM8_attn_d64_Set_attn_weights(XM8_attn_d64 *InstancePtr, u64 Data);
u64 XM8_attn_d64_Get_attn_weights(XM8_attn_d64 *InstancePtr);
void XM8_attn_d64_Set_in_q(XM8_attn_d64 *InstancePtr, u64 Data);
u64 XM8_attn_d64_Get_in_q(XM8_attn_d64 *InstancePtr);
void XM8_attn_d64_Set_in_k(XM8_attn_d64 *InstancePtr, u64 Data);
u64 XM8_attn_d64_Get_in_k(XM8_attn_d64 *InstancePtr);
void XM8_attn_d64_Set_in_v(XM8_attn_d64 *InstancePtr, u64 Data);
u64 XM8_attn_d64_Get_in_v(XM8_attn_d64 *InstancePtr);

#ifdef __cplusplus
}
#endif

#endif
