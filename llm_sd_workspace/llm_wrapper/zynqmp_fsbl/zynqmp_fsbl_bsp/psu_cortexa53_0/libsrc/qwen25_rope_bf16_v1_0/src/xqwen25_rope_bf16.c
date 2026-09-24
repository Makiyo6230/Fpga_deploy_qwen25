// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
/***************************** Include Files *********************************/
#include "xqwen25_rope_bf16.h"

/************************** Function Implementation *************************/
#ifndef __linux__
int XQwen25_rope_bf16_CfgInitialize(XQwen25_rope_bf16 *InstancePtr, XQwen25_rope_bf16_Config *ConfigPtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(ConfigPtr != NULL);

    InstancePtr->Control_BaseAddress = ConfigPtr->Control_BaseAddress;
    InstancePtr->IsReady = XIL_COMPONENT_IS_READY;

    return XST_SUCCESS;
}
#endif

void XQwen25_rope_bf16_Start(XQwen25_rope_bf16 *InstancePtr) {
    u32 Data;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_rope_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_AP_CTRL) & 0x80;
    XQwen25_rope_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_AP_CTRL, Data | 0x01);
}

u32 XQwen25_rope_bf16_IsDone(XQwen25_rope_bf16 *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_rope_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_AP_CTRL);
    return (Data >> 1) & 0x1;
}

u32 XQwen25_rope_bf16_IsIdle(XQwen25_rope_bf16 *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_rope_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_AP_CTRL);
    return (Data >> 2) & 0x1;
}

u32 XQwen25_rope_bf16_IsReady(XQwen25_rope_bf16 *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_rope_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_AP_CTRL);
    // check ap_start to see if the pcore is ready for next input
    return !(Data & 0x1);
}

void XQwen25_rope_bf16_EnableAutoRestart(XQwen25_rope_bf16 *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_rope_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_AP_CTRL, 0x80);
}

void XQwen25_rope_bf16_DisableAutoRestart(XQwen25_rope_bf16 *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_rope_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_AP_CTRL, 0);
}

void XQwen25_rope_bf16_Set_q_proj(XQwen25_rope_bf16 *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_rope_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_Q_PROJ_DATA, (u32)(Data));
    XQwen25_rope_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_Q_PROJ_DATA + 4, (u32)(Data >> 32));
}

u64 XQwen25_rope_bf16_Get_q_proj(XQwen25_rope_bf16 *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_rope_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_Q_PROJ_DATA);
    Data += (u64)XQwen25_rope_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_Q_PROJ_DATA + 4) << 32;
    return Data;
}

void XQwen25_rope_bf16_Set_k_proj(XQwen25_rope_bf16 *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_rope_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_K_PROJ_DATA, (u32)(Data));
    XQwen25_rope_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_K_PROJ_DATA + 4, (u32)(Data >> 32));
}

u64 XQwen25_rope_bf16_Get_k_proj(XQwen25_rope_bf16 *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_rope_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_K_PROJ_DATA);
    Data += (u64)XQwen25_rope_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_K_PROJ_DATA + 4) << 32;
    return Data;
}

void XQwen25_rope_bf16_Set_rope_cos(XQwen25_rope_bf16 *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_rope_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_ROPE_COS_DATA, (u32)(Data));
    XQwen25_rope_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_ROPE_COS_DATA + 4, (u32)(Data >> 32));
}

u64 XQwen25_rope_bf16_Get_rope_cos(XQwen25_rope_bf16 *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_rope_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_ROPE_COS_DATA);
    Data += (u64)XQwen25_rope_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_ROPE_COS_DATA + 4) << 32;
    return Data;
}

void XQwen25_rope_bf16_Set_rope_sin(XQwen25_rope_bf16 *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_rope_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_ROPE_SIN_DATA, (u32)(Data));
    XQwen25_rope_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_ROPE_SIN_DATA + 4, (u32)(Data >> 32));
}

u64 XQwen25_rope_bf16_Get_rope_sin(XQwen25_rope_bf16 *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_rope_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_ROPE_SIN_DATA);
    Data += (u64)XQwen25_rope_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_ROPE_SIN_DATA + 4) << 32;
    return Data;
}

void XQwen25_rope_bf16_Set_q_states(XQwen25_rope_bf16 *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_rope_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_Q_STATES_DATA, (u32)(Data));
    XQwen25_rope_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_Q_STATES_DATA + 4, (u32)(Data >> 32));
}

u64 XQwen25_rope_bf16_Get_q_states(XQwen25_rope_bf16 *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_rope_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_Q_STATES_DATA);
    Data += (u64)XQwen25_rope_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_Q_STATES_DATA + 4) << 32;
    return Data;
}

void XQwen25_rope_bf16_Set_k_states(XQwen25_rope_bf16 *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_rope_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_K_STATES_DATA, (u32)(Data));
    XQwen25_rope_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_K_STATES_DATA + 4, (u32)(Data >> 32));
}

u64 XQwen25_rope_bf16_Get_k_states(XQwen25_rope_bf16 *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_rope_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_K_STATES_DATA);
    Data += (u64)XQwen25_rope_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_K_STATES_DATA + 4) << 32;
    return Data;
}

void XQwen25_rope_bf16_Set_B(XQwen25_rope_bf16 *InstancePtr, u32 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_rope_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_B_DATA, Data);
}

u32 XQwen25_rope_bf16_Get_B(XQwen25_rope_bf16 *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_rope_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_B_DATA);
    return Data;
}

void XQwen25_rope_bf16_Set_T(XQwen25_rope_bf16 *InstancePtr, u32 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_rope_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_T_DATA, Data);
}

u32 XQwen25_rope_bf16_Get_T(XQwen25_rope_bf16 *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQwen25_rope_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_T_DATA);
    return Data;
}

void XQwen25_rope_bf16_InterruptGlobalEnable(XQwen25_rope_bf16 *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_rope_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_GIE, 1);
}

void XQwen25_rope_bf16_InterruptGlobalDisable(XQwen25_rope_bf16 *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_rope_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_GIE, 0);
}

void XQwen25_rope_bf16_InterruptEnable(XQwen25_rope_bf16 *InstancePtr, u32 Mask) {
    u32 Register;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Register =  XQwen25_rope_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_IER);
    XQwen25_rope_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_IER, Register | Mask);
}

void XQwen25_rope_bf16_InterruptDisable(XQwen25_rope_bf16 *InstancePtr, u32 Mask) {
    u32 Register;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Register =  XQwen25_rope_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_IER);
    XQwen25_rope_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_IER, Register & (~Mask));
}

void XQwen25_rope_bf16_InterruptClear(XQwen25_rope_bf16 *InstancePtr, u32 Mask) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQwen25_rope_bf16_WriteReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_ISR, Mask);
}

u32 XQwen25_rope_bf16_InterruptGetEnabled(XQwen25_rope_bf16 *InstancePtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    return XQwen25_rope_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_IER);
}

u32 XQwen25_rope_bf16_InterruptGetStatus(XQwen25_rope_bf16 *InstancePtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    return XQwen25_rope_bf16_ReadReg(InstancePtr->Control_BaseAddress, XQWEN25_ROPE_BF16_CONTROL_ADDR_ISR);
}

