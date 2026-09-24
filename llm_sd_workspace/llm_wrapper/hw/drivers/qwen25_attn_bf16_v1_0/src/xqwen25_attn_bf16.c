// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
/***************************** Include Files *********************************/
#include "xqwen25_attn_bf16.h"

/************************** Function Implementation *************************/
#ifndef __linux__
int XQwen25_attn_bf16_CfgInitialize(XQwen25_attn_bf16 *InstancePtr, XQwen25_attn_bf16_Config *ConfigPtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(ConfigPtr != NULL);

    InstancePtr->Control_BaseAddress = ConfigPtr->Control_BaseAddress;
    InstancePtr->IsReady = XIL_COMPONENT_IS_READY;

    return XST_SUCCESS;
}
#endif

void XQwen25_attn_bf16_Start(XQwen25_attn_bf16 *InstancePtr) {
    u32 Data;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_AP_CTRL) & 0x80;
    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_AP_CTRL, Data | 0x01);
}

u32 XQwen25_attn_bf16_IsDone(XQwen25_attn_bf16 *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_AP_CTRL);
    return (Data >> 1) & 0x1;
}

u32 XQwen25_attn_bf16_IsIdle(XQwen25_attn_bf16 *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_AP_CTRL);
    return (Data >> 2) & 0x1;
}

u32 XQwen25_attn_bf16_IsReady(XQwen25_attn_bf16 *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_AP_CTRL);
    // check ap_start to see if the pcore is ready for next input
    return !(Data & 0x1);
}

void XQwen25_attn_bf16_EnableAutoRestart(XQwen25_attn_bf16 *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_AP_CTRL, 0x80);
}

void XQwen25_attn_bf16_DisableAutoRestart(XQwen25_attn_bf16 *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_AP_CTRL, 0);
}

void XQwen25_attn_bf16_Set_in_q(XQwen25_attn_bf16 *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_IN_Q_DATA, (u32)(Data));
    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_IN_Q_DATA + 4, (u32)(Data >> 32));
}

u64 XQwen25_attn_bf16_Get_in_q(XQwen25_attn_bf16 *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_IN_Q_DATA);
    Data += (u64)XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_IN_Q_DATA + 4) << 32;
    return Data;
}

void XQwen25_attn_bf16_Set_in_k(XQwen25_attn_bf16 *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_IN_K_DATA, (u32)(Data));
    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_IN_K_DATA + 4, (u32)(Data >> 32));
}

u64 XQwen25_attn_bf16_Get_in_k(XQwen25_attn_bf16 *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_IN_K_DATA);
    Data += (u64)XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_IN_K_DATA + 4) << 32;
    return Data;
}

void XQwen25_attn_bf16_Set_in_v(XQwen25_attn_bf16 *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_IN_V_DATA, (u32)(Data));
    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_IN_V_DATA + 4, (u32)(Data >> 32));
}

u64 XQwen25_attn_bf16_Get_in_v(XQwen25_attn_bf16 *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_IN_V_DATA);
    Data += (u64)XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_IN_V_DATA + 4) << 32;
    return Data;
}

void XQwen25_attn_bf16_Set_attn_output(XQwen25_attn_bf16 *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_ATTN_OUTPUT_DATA, (u32)(Data));
    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_ATTN_OUTPUT_DATA + 4, (u32)(Data >> 32));
}

u64 XQwen25_attn_bf16_Get_attn_output(XQwen25_attn_bf16 *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_ATTN_OUTPUT_DATA);
    Data += (u64)XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_ATTN_OUTPUT_DATA + 4) << 32;
    return Data;
}

void XQwen25_attn_bf16_Set_attn_weights(XQwen25_attn_bf16 *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_ATTN_WEIGHTS_DATA, (u32)(Data));
    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_ATTN_WEIGHTS_DATA + 4, (u32)(Data >> 32));
}

u64 XQwen25_attn_bf16_Get_attn_weights(XQwen25_attn_bf16 *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_ATTN_WEIGHTS_DATA);
    Data += (u64)XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_ATTN_WEIGHTS_DATA + 4) << 32;
    return Data;
}

void XQwen25_attn_bf16_Set_B(XQwen25_attn_bf16 *InstancePtr, u32 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_B_DATA, Data);
}

u32 XQwen25_attn_bf16_Get_B(XQwen25_attn_bf16 *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_B_DATA);
    return Data;
}

void XQwen25_attn_bf16_Set_T(XQwen25_attn_bf16 *InstancePtr, u32 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_T_DATA, Data);
}

u32 XQwen25_attn_bf16_Get_T(XQwen25_attn_bf16 *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_T_DATA);
    return Data;
}

void XQwen25_attn_bf16_Set_CL(XQwen25_attn_bf16 *InstancePtr, u32 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_CL_DATA, Data);
}

u32 XQwen25_attn_bf16_Get_CL(XQwen25_attn_bf16 *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_CL_DATA);
    return Data;
}

void XQwen25_attn_bf16_Set_causal(XQwen25_attn_bf16 *InstancePtr, u32 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_CAUSAL_DATA, Data);
}

u32 XQwen25_attn_bf16_Get_causal(XQwen25_attn_bf16 *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_CAUSAL_DATA);
    return Data;
}

void XQwen25_attn_bf16_Set_pl_k_cache(XQwen25_attn_bf16 *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_PL_K_CACHE_DATA, (u32)(Data));
    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_PL_K_CACHE_DATA + 4, (u32)(Data >> 32));
}

u64 XQwen25_attn_bf16_Get_pl_k_cache(XQwen25_attn_bf16 *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_PL_K_CACHE_DATA);
    Data += (u64)XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_PL_K_CACHE_DATA + 4) << 32;
    return Data;
}

void XQwen25_attn_bf16_Set_pl_v_cache(XQwen25_attn_bf16 *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_PL_V_CACHE_DATA, (u32)(Data));
    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_PL_V_CACHE_DATA + 4, (u32)(Data >> 32));
}

u64 XQwen25_attn_bf16_Get_pl_v_cache(XQwen25_attn_bf16 *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_PL_V_CACHE_DATA);
    Data += (u64)XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_PL_V_CACHE_DATA + 4) << 32;
    return Data;
}

void XQwen25_attn_bf16_Set_layer_id(XQwen25_attn_bf16 *InstancePtr, u32 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_LAYER_ID_DATA, Data);
}

u32 XQwen25_attn_bf16_Get_layer_id(XQwen25_attn_bf16 *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_LAYER_ID_DATA);
    return Data;
}

void XQwen25_attn_bf16_Set_cache_stride(XQwen25_attn_bf16 *InstancePtr, u32 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_CACHE_STRIDE_DATA, Data);
}

u32 XQwen25_attn_bf16_Get_cache_stride(XQwen25_attn_bf16 *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_CACHE_STRIDE_DATA);
    return Data;
}

void XQwen25_attn_bf16_Set_use_pl_kv(XQwen25_attn_bf16 *InstancePtr, u32 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_USE_PL_KV_DATA, Data);
}

u32 XQwen25_attn_bf16_Get_use_pl_kv(XQwen25_attn_bf16 *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_USE_PL_KV_DATA);
    return Data;
}

void XQwen25_attn_bf16_InterruptGlobalEnable(XQwen25_attn_bf16 *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_GIE, 1);
}

void XQwen25_attn_bf16_InterruptGlobalDisable(XQwen25_attn_bf16 *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_GIE, 0);
}

void XQwen25_attn_bf16_InterruptEnable(XQwen25_attn_bf16 *InstancePtr, u32 Mask) {
    u32 Register;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Register =  XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_IER);
    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_IER, Register | Mask);
}

void XQwen25_attn_bf16_InterruptDisable(XQwen25_attn_bf16 *InstancePtr, u32 Mask) {
    u32 Register;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Register =  XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_IER);
    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_IER, Register & (~Mask));
}

void XQwen25_attn_bf16_InterruptClear(XQwen25_attn_bf16 *InstancePtr, u32 Mask) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_attn_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_ISR, Mask);
}

u32 XQwen25_attn_bf16_InterruptGetEnabled(XQwen25_attn_bf16 *InstancePtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    return XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_IER);
}

u32 XQwen25_attn_bf16_InterruptGetStatus(XQwen25_attn_bf16 *InstancePtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    return XQwen25_attn_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ATTN_BF16_CONTROL_ADDR_ISR);
}

