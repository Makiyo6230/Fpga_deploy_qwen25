// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
#ifndef XTOKEN_EMBEDDING_H
#define XTOKEN_EMBEDDING_H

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
#include "xtoken_embedding_hw.h"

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
} XToken_embedding_Config;
#endif

typedef struct {
    u64 Control_BaseAddress;
    u32 IsReady;
} XToken_embedding;

typedef u32 word_type;

/***************** Macros (Inline Functions) Definitions *********************/
#ifndef __linux__
#define XToken_embedding_WriteReg(BaseAddress, RegOffset, Data) \
    Xil_Out32((BaseAddress) + (RegOffset), (u32)(Data))
#define XToken_embedding_ReadReg(BaseAddress, RegOffset) \
    Xil_In32((BaseAddress) + (RegOffset))
#else
#define XToken_embedding_WriteReg(BaseAddress, RegOffset, Data) \
    *(volatile u32*)((BaseAddress) + (RegOffset)) = (u32)(Data)
#define XToken_embedding_ReadReg(BaseAddress, RegOffset) \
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
int XToken_embedding_Initialize(XToken_embedding *InstancePtr, u16 DeviceId);
XToken_embedding_Config* XToken_embedding_LookupConfig(u16 DeviceId);
int XToken_embedding_CfgInitialize(XToken_embedding *InstancePtr, XToken_embedding_Config *ConfigPtr);
#else
int XToken_embedding_Initialize(XToken_embedding *InstancePtr, const char* InstanceName);
int XToken_embedding_Release(XToken_embedding *InstancePtr);
#endif

void XToken_embedding_Start(XToken_embedding *InstancePtr);
u32 XToken_embedding_IsDone(XToken_embedding *InstancePtr);
u32 XToken_embedding_IsIdle(XToken_embedding *InstancePtr);
u32 XToken_embedding_IsReady(XToken_embedding *InstancePtr);
void XToken_embedding_EnableAutoRestart(XToken_embedding *InstancePtr);
void XToken_embedding_DisableAutoRestart(XToken_embedding *InstancePtr);

void XToken_embedding_Set_input_ids(XToken_embedding *InstancePtr, u64 Data);
u64 XToken_embedding_Get_input_ids(XToken_embedding *InstancePtr);
void XToken_embedding_Set_embedding_table(XToken_embedding *InstancePtr, u64 Data);
u64 XToken_embedding_Get_embedding_table(XToken_embedding *InstancePtr);
void XToken_embedding_Set_output_r(XToken_embedding *InstancePtr, u64 Data);
u64 XToken_embedding_Get_output_r(XToken_embedding *InstancePtr);
void XToken_embedding_Set_token_count(XToken_embedding *InstancePtr, u32 Data);
u32 XToken_embedding_Get_token_count(XToken_embedding *InstancePtr);
void XToken_embedding_Set_hidden_size(XToken_embedding *InstancePtr, u32 Data);
u32 XToken_embedding_Get_hidden_size(XToken_embedding *InstancePtr);
void XToken_embedding_Set_vocab_size(XToken_embedding *InstancePtr, u32 Data);
u32 XToken_embedding_Get_vocab_size(XToken_embedding *InstancePtr);
u32 XToken_embedding_Get_status(XToken_embedding *InstancePtr);
u32 XToken_embedding_Get_status_vld(XToken_embedding *InstancePtr);

void XToken_embedding_InterruptGlobalEnable(XToken_embedding *InstancePtr);
void XToken_embedding_InterruptGlobalDisable(XToken_embedding *InstancePtr);
void XToken_embedding_InterruptEnable(XToken_embedding *InstancePtr, u32 Mask);
void XToken_embedding_InterruptDisable(XToken_embedding *InstancePtr, u32 Mask);
void XToken_embedding_InterruptClear(XToken_embedding *InstancePtr, u32 Mask);
u32 XToken_embedding_InterruptGetEnabled(XToken_embedding *InstancePtr);
u32 XToken_embedding_InterruptGetStatus(XToken_embedding *InstancePtr);

#ifdef __cplusplus
}
#endif

#endif
