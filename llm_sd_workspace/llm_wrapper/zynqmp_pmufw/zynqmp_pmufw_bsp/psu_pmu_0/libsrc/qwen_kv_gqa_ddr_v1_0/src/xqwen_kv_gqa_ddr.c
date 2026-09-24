// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
/***************************** Include Files *********************************/
#include "xqwen_kv_gqa_ddr.h"

/************************** Function Implementation *************************/
#ifndef __linux__
int XQwen_kv_gqa_ddr_CfgInitialize(XQwen_kv_gqa_ddr *InstancePtr, XQwen_kv_gqa_ddr_Config *ConfigPtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(ConfigPtr != NULL);

    InstancePtr->Control_BaseAddress = ConfigPtr->Control_BaseAddress;
    InstancePtr->Control_r_BaseAddress = ConfigPtr->Control_r_BaseAddress;
    InstancePtr->IsReady = XIL_COMPONENT_IS_READY;

    return XST_SUCCESS;
}
#endif

void XQwen_kv_gqa_ddr_Start(XQwen_kv_gqa_ddr *InstancePtr) {
    u32 Data;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_ADDR_AP_CTRL) & 0x80;
    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_ADDR_AP_CTRL, Data | 0x01);
}

u32 XQwen_kv_gqa_ddr_IsDone(XQwen_kv_gqa_ddr *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_ADDR_AP_CTRL);
    return (Data >> 1) & 0x1;
}

u32 XQwen_kv_gqa_ddr_IsIdle(XQwen_kv_gqa_ddr *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_ADDR_AP_CTRL);
    return (Data >> 2) & 0x1;
}

u32 XQwen_kv_gqa_ddr_IsReady(XQwen_kv_gqa_ddr *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_ADDR_AP_CTRL);
    // check ap_start to see if the pcore is ready for next input
    return !(Data & 0x1);
}

void XQwen_kv_gqa_ddr_EnableAutoRestart(XQwen_kv_gqa_ddr *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_ADDR_AP_CTRL, 0x80);
}

void XQwen_kv_gqa_ddr_DisableAutoRestart(XQwen_kv_gqa_ddr *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_ADDR_AP_CTRL, 0);
}

void XQwen_kv_gqa_ddr_Set_layer_id(XQwen_kv_gqa_ddr *InstancePtr, u32 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_ADDR_LAYER_ID_DATA, Data);
}

u32 XQwen_kv_gqa_ddr_Get_layer_id(XQwen_kv_gqa_ddr *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_ADDR_LAYER_ID_DATA);
    return Data;
}

void XQwen_kv_gqa_ddr_Set_start_pos(XQwen_kv_gqa_ddr *InstancePtr, u32 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_ADDR_START_POS_DATA, Data);
}

u32 XQwen_kv_gqa_ddr_Get_start_pos(XQwen_kv_gqa_ddr *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_ADDR_START_POS_DATA);
    return Data;
}

void XQwen_kv_gqa_ddr_Set_token_count(XQwen_kv_gqa_ddr *InstancePtr, u32 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_ADDR_TOKEN_COUNT_DATA, Data);
}

u32 XQwen_kv_gqa_ddr_Get_token_count(XQwen_kv_gqa_ddr *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_ADDR_TOKEN_COUNT_DATA);
    return Data;
}

void XQwen_kv_gqa_ddr_Set_emit_repeated(XQwen_kv_gqa_ddr *InstancePtr, u32 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_ADDR_EMIT_REPEATED_DATA, Data);
}

u32 XQwen_kv_gqa_ddr_Get_emit_repeated(XQwen_kv_gqa_ddr *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_ADDR_EMIT_REPEATED_DATA);
    return Data;
}

void XQwen_kv_gqa_ddr_Set_k_input(XQwen_kv_gqa_ddr *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_K_INPUT_DATA, (u32)(Data));
    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_K_INPUT_DATA + 4, (u32)(Data >> 32));
}

u64 XQwen_kv_gqa_ddr_Get_k_input(XQwen_kv_gqa_ddr *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_K_INPUT_DATA);
    Data += (u64)XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_K_INPUT_DATA + 4) << 32;
    return Data;
}

void XQwen_kv_gqa_ddr_Set_v_input(XQwen_kv_gqa_ddr *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_V_INPUT_DATA, (u32)(Data));
    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_V_INPUT_DATA + 4, (u32)(Data >> 32));
}

u64 XQwen_kv_gqa_ddr_Get_v_input(XQwen_kv_gqa_ddr *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_V_INPUT_DATA);
    Data += (u64)XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_V_INPUT_DATA + 4) << 32;
    return Data;
}

void XQwen_kv_gqa_ddr_Set_k_cache(XQwen_kv_gqa_ddr *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_K_CACHE_DATA, (u32)(Data));
    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_K_CACHE_DATA + 4, (u32)(Data >> 32));
}

u64 XQwen_kv_gqa_ddr_Get_k_cache(XQwen_kv_gqa_ddr *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_K_CACHE_DATA);
    Data += (u64)XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_K_CACHE_DATA + 4) << 32;
    return Data;
}

void XQwen_kv_gqa_ddr_Set_v_cache(XQwen_kv_gqa_ddr *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_V_CACHE_DATA, (u32)(Data));
    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_V_CACHE_DATA + 4, (u32)(Data >> 32));
}

u64 XQwen_kv_gqa_ddr_Get_v_cache(XQwen_kv_gqa_ddr *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_V_CACHE_DATA);
    Data += (u64)XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_V_CACHE_DATA + 4) << 32;
    return Data;
}

void XQwen_kv_gqa_ddr_Set_k_repeated_debug(XQwen_kv_gqa_ddr *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_K_REPEATED_DEBUG_DATA, (u32)(Data));
    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_K_REPEATED_DEBUG_DATA + 4, (u32)(Data >> 32));
}

u64 XQwen_kv_gqa_ddr_Get_k_repeated_debug(XQwen_kv_gqa_ddr *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_K_REPEATED_DEBUG_DATA);
    Data += (u64)XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_K_REPEATED_DEBUG_DATA + 4) << 32;
    return Data;
}

void XQwen_kv_gqa_ddr_Set_v_repeated_debug(XQwen_kv_gqa_ddr *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_V_REPEATED_DEBUG_DATA, (u32)(Data));
    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_V_REPEATED_DEBUG_DATA + 4, (u32)(Data >> 32));
}

u64 XQwen_kv_gqa_ddr_Get_v_repeated_debug(XQwen_kv_gqa_ddr *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_V_REPEATED_DEBUG_DATA);
    Data += (u64)XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_V_REPEATED_DEBUG_DATA + 4) << 32;
    return Data;
}

void XQwen_kv_gqa_ddr_Set_cache_len_after_update(XQwen_kv_gqa_ddr *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_CACHE_LEN_AFTER_UPDATE_DATA, (u32)(Data));
    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_CACHE_LEN_AFTER_UPDATE_DATA + 4, (u32)(Data >> 32));
}

u64 XQwen_kv_gqa_ddr_Get_cache_len_after_update(XQwen_kv_gqa_ddr *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_CACHE_LEN_AFTER_UPDATE_DATA);
    Data += (u64)XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_CACHE_LEN_AFTER_UPDATE_DATA + 4) << 32;
    return Data;
}

void XQwen_kv_gqa_ddr_Set_status(XQwen_kv_gqa_ddr *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_STATUS_DATA, (u32)(Data));
    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_STATUS_DATA + 4, (u32)(Data >> 32));
}

u64 XQwen_kv_gqa_ddr_Get_status(XQwen_kv_gqa_ddr *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_STATUS_DATA);
    Data += (u64)XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_r_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_STATUS_DATA + 4) << 32;
    return Data;
}

void XQwen_kv_gqa_ddr_InterruptGlobalEnable(XQwen_kv_gqa_ddr *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_ADDR_GIE, 1);
}

void XQwen_kv_gqa_ddr_InterruptGlobalDisable(XQwen_kv_gqa_ddr *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_ADDR_GIE, 0);
}

void XQwen_kv_gqa_ddr_InterruptEnable(XQwen_kv_gqa_ddr *InstancePtr, u32 Mask) {
    u32 Register;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Register =  XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_ADDR_IER);
    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_ADDR_IER, Register | Mask);
}

void XQwen_kv_gqa_ddr_InterruptDisable(XQwen_kv_gqa_ddr *InstancePtr, u32 Mask) {
    u32 Register;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Register =  XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_ADDR_IER);
    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_ADDR_IER, Register & (~Mask));
}

void XQwen_kv_gqa_ddr_InterruptClear(XQwen_kv_gqa_ddr *InstancePtr, u32 Mask) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen_kv_gqa_ddr_WriteReg(InstancePtr->Control_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_ADDR_ISR, Mask);
}

u32 XQwen_kv_gqa_ddr_InterruptGetEnabled(XQwen_kv_gqa_ddr *InstancePtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    return XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_ADDR_IER);
}

u32 XQwen_kv_gqa_ddr_InterruptGetStatus(XQwen_kv_gqa_ddr *InstancePtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    return XQwen_kv_gqa_ddr_ReadReg(InstancePtr->Control_BaseAddress, XQWEN_KV_GQA_DDR_CONTROL_ADDR_ISR);
}

