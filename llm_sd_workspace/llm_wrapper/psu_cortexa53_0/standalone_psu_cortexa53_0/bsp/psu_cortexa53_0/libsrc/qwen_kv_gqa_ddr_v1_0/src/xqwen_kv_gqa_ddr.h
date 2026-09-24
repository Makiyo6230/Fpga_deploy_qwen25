// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
#ifndef XQWEN_KV_GQA_DDR_H
#define XQWEN_KV_GQA_DDR_H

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
#include "xqwen_kv_gqa_ddr_hw.h"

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
    u32 Control_r_BaseAddress;
} XQwen_kv_gqa_ddr_Config;
#endif

typedef struct {
    u64 Control_BaseAddress;
    u64 Control_r_BaseAddress;
    u32 IsReady;
} XQwen_kv_gqa_ddr;

typedef u32 word_type;

/***************** Macros (Inline Functions) Definitions *********************/
#ifndef __linux__
#define XQwen_kv_gqa_ddr_WriteReg(BaseAddress, RegOffset, Data) \
    Xil_Out32((BaseAddress) + (RegOffset), (u32)(Data))
#define XQwen_kv_gqa_ddr_ReadReg(BaseAddress, RegOffset) \
    Xil_In32((BaseAddress) + (RegOffset))
#else
#define XQwen_kv_gqa_ddr_WriteReg(BaseAddress, RegOffset, Data) \
    *(volatile u32*)((BaseAddress) + (RegOffset)) = (u32)(Data)
#define XQwen_kv_gqa_ddr_ReadReg(BaseAddress, RegOffset) \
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
int XQwen_kv_gqa_ddr_Initialize(XQwen_kv_gqa_ddr *InstancePtr, u16 DeviceId);
XQwen_kv_gqa_ddr_Config* XQwen_kv_gqa_ddr_LookupConfig(u16 DeviceId);
int XQwen_kv_gqa_ddr_CfgInitialize(XQwen_kv_gqa_ddr *InstancePtr, XQwen_kv_gqa_ddr_Config *ConfigPtr);
#else
int XQwen_kv_gqa_ddr_Initialize(XQwen_kv_gqa_ddr *InstancePtr, const char* InstanceName);
int XQwen_kv_gqa_ddr_Release(XQwen_kv_gqa_ddr *InstancePtr);
#endif

void XQwen_kv_gqa_ddr_Start(XQwen_kv_gqa_ddr *InstancePtr);
u32 XQwen_kv_gqa_ddr_IsDone(XQwen_kv_gqa_ddr *InstancePtr);
u32 XQwen_kv_gqa_ddr_IsIdle(XQwen_kv_gqa_ddr *InstancePtr);
u32 XQwen_kv_gqa_ddr_IsReady(XQwen_kv_gqa_ddr *InstancePtr);
void XQwen_kv_gqa_ddr_EnableAutoRestart(XQwen_kv_gqa_ddr *InstancePtr);
void XQwen_kv_gqa_ddr_DisableAutoRestart(XQwen_kv_gqa_ddr *InstancePtr);

void XQwen_kv_gqa_ddr_Set_layer_id(XQwen_kv_gqa_ddr *InstancePtr, u32 Data);
u32 XQwen_kv_gqa_ddr_Get_layer_id(XQwen_kv_gqa_ddr *InstancePtr);
void XQwen_kv_gqa_ddr_Set_start_pos(XQwen_kv_gqa_ddr *InstancePtr, u32 Data);
u32 XQwen_kv_gqa_ddr_Get_start_pos(XQwen_kv_gqa_ddr *InstancePtr);
void XQwen_kv_gqa_ddr_Set_token_count(XQwen_kv_gqa_ddr *InstancePtr, u32 Data);
u32 XQwen_kv_gqa_ddr_Get_token_count(XQwen_kv_gqa_ddr *InstancePtr);
void XQwen_kv_gqa_ddr_Set_emit_repeated(XQwen_kv_gqa_ddr *InstancePtr, u32 Data);
u32 XQwen_kv_gqa_ddr_Get_emit_repeated(XQwen_kv_gqa_ddr *InstancePtr);
void XQwen_kv_gqa_ddr_Set_k_input(XQwen_kv_gqa_ddr *InstancePtr, u64 Data);
u64 XQwen_kv_gqa_ddr_Get_k_input(XQwen_kv_gqa_ddr *InstancePtr);
void XQwen_kv_gqa_ddr_Set_v_input(XQwen_kv_gqa_ddr *InstancePtr, u64 Data);
u64 XQwen_kv_gqa_ddr_Get_v_input(XQwen_kv_gqa_ddr *InstancePtr);
void XQwen_kv_gqa_ddr_Set_k_cache(XQwen_kv_gqa_ddr *InstancePtr, u64 Data);
u64 XQwen_kv_gqa_ddr_Get_k_cache(XQwen_kv_gqa_ddr *InstancePtr);
void XQwen_kv_gqa_ddr_Set_v_cache(XQwen_kv_gqa_ddr *InstancePtr, u64 Data);
u64 XQwen_kv_gqa_ddr_Get_v_cache(XQwen_kv_gqa_ddr *InstancePtr);
void XQwen_kv_gqa_ddr_Set_k_repeated_debug(XQwen_kv_gqa_ddr *InstancePtr, u64 Data);
u64 XQwen_kv_gqa_ddr_Get_k_repeated_debug(XQwen_kv_gqa_ddr *InstancePtr);
void XQwen_kv_gqa_ddr_Set_v_repeated_debug(XQwen_kv_gqa_ddr *InstancePtr, u64 Data);
u64 XQwen_kv_gqa_ddr_Get_v_repeated_debug(XQwen_kv_gqa_ddr *InstancePtr);
void XQwen_kv_gqa_ddr_Set_cache_len_after_update(XQwen_kv_gqa_ddr *InstancePtr, u64 Data);
u64 XQwen_kv_gqa_ddr_Get_cache_len_after_update(XQwen_kv_gqa_ddr *InstancePtr);
void XQwen_kv_gqa_ddr_Set_status(XQwen_kv_gqa_ddr *InstancePtr, u64 Data);
u64 XQwen_kv_gqa_ddr_Get_status(XQwen_kv_gqa_ddr *InstancePtr);

void XQwen_kv_gqa_ddr_InterruptGlobalEnable(XQwen_kv_gqa_ddr *InstancePtr);
void XQwen_kv_gqa_ddr_InterruptGlobalDisable(XQwen_kv_gqa_ddr *InstancePtr);
void XQwen_kv_gqa_ddr_InterruptEnable(XQwen_kv_gqa_ddr *InstancePtr, u32 Mask);
void XQwen_kv_gqa_ddr_InterruptDisable(XQwen_kv_gqa_ddr *InstancePtr, u32 Mask);
void XQwen_kv_gqa_ddr_InterruptClear(XQwen_kv_gqa_ddr *InstancePtr, u32 Mask);
u32 XQwen_kv_gqa_ddr_InterruptGetEnabled(XQwen_kv_gqa_ddr *InstancePtr);
u32 XQwen_kv_gqa_ddr_InterruptGetStatus(XQwen_kv_gqa_ddr *InstancePtr);

#ifdef __cplusplus
}
#endif

#endif
