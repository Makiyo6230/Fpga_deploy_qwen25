// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
#ifndef XM5_ROPE_D64_H
#define XM5_ROPE_D64_H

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
#include "xm5_rope_d64_hw.h"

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
} XM5_rope_d64_Config;
#endif

typedef struct {
    u64 Control_BaseAddress;
    u32 IsReady;
} XM5_rope_d64;

typedef u32 word_type;

/***************** Macros (Inline Functions) Definitions *********************/
#ifndef __linux__
#define XM5_rope_d64_WriteReg(BaseAddress, RegOffset, Data) \
    Xil_Out32((BaseAddress) + (RegOffset), (u32)(Data))
#define XM5_rope_d64_ReadReg(BaseAddress, RegOffset) \
    Xil_In32((BaseAddress) + (RegOffset))
#else
#define XM5_rope_d64_WriteReg(BaseAddress, RegOffset, Data) \
    *(volatile u32*)((BaseAddress) + (RegOffset)) = (u32)(Data)
#define XM5_rope_d64_ReadReg(BaseAddress, RegOffset) \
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
int XM5_rope_d64_Initialize(XM5_rope_d64 *InstancePtr, u16 DeviceId);
XM5_rope_d64_Config* XM5_rope_d64_LookupConfig(u16 DeviceId);
int XM5_rope_d64_CfgInitialize(XM5_rope_d64 *InstancePtr, XM5_rope_d64_Config *ConfigPtr);
#else
int XM5_rope_d64_Initialize(XM5_rope_d64 *InstancePtr, const char* InstanceName);
int XM5_rope_d64_Release(XM5_rope_d64 *InstancePtr);
#endif


void XM5_rope_d64_Set_q_states(XM5_rope_d64 *InstancePtr, u64 Data);
u64 XM5_rope_d64_Get_q_states(XM5_rope_d64 *InstancePtr);
void XM5_rope_d64_Set_k_states(XM5_rope_d64 *InstancePtr, u64 Data);
u64 XM5_rope_d64_Get_k_states(XM5_rope_d64 *InstancePtr);
void XM5_rope_d64_Set_q_proj(XM5_rope_d64 *InstancePtr, u64 Data);
u64 XM5_rope_d64_Get_q_proj(XM5_rope_d64 *InstancePtr);
void XM5_rope_d64_Set_k_proj(XM5_rope_d64 *InstancePtr, u64 Data);
u64 XM5_rope_d64_Get_k_proj(XM5_rope_d64 *InstancePtr);
void XM5_rope_d64_Set_rope_cos(XM5_rope_d64 *InstancePtr, u64 Data);
u64 XM5_rope_d64_Get_rope_cos(XM5_rope_d64 *InstancePtr);
void XM5_rope_d64_Set_rope_sin(XM5_rope_d64 *InstancePtr, u64 Data);
u64 XM5_rope_d64_Get_rope_sin(XM5_rope_d64 *InstancePtr);

#ifdef __cplusplus
}
#endif

#endif
