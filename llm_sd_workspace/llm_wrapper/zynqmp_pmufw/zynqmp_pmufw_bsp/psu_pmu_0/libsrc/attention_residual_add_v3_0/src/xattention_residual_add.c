// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
/***************************** Include Files *********************************/
#include "xattention_residual_add.h"

/************************** Function Implementation *************************/
#ifndef __linux__
int XAttention_residual_add_CfgInitialize(XAttention_residual_add *InstancePtr, XAttention_residual_add_Config *ConfigPtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(ConfigPtr != NULL);

    InstancePtr->Control_BaseAddress = ConfigPtr->Control_BaseAddress;
    InstancePtr->IsReady = XIL_COMPONENT_IS_READY;

    return XST_SUCCESS;
}
#endif

void XAttention_residual_add_Start(XAttention_residual_add *InstancePtr) {
    u32 Data;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XAttention_residual_add_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_AP_CTRL) & 0x80;
    XAttention_residual_add_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_AP_CTRL, Data | 0x01);
}

u32 XAttention_residual_add_IsDone(XAttention_residual_add *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XAttention_residual_add_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_AP_CTRL);
    return (Data >> 1) & 0x1;
}

u32 XAttention_residual_add_IsIdle(XAttention_residual_add *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XAttention_residual_add_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_AP_CTRL);
    return (Data >> 2) & 0x1;
}

u32 XAttention_residual_add_IsReady(XAttention_residual_add *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XAttention_residual_add_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_AP_CTRL);
    // check ap_start to see if the pcore is ready for next input
    return !(Data & 0x1);
}

void XAttention_residual_add_EnableAutoRestart(XAttention_residual_add *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAttention_residual_add_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_AP_CTRL, 0x80);
}

void XAttention_residual_add_DisableAutoRestart(XAttention_residual_add *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAttention_residual_add_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_AP_CTRL, 0);
}

void XAttention_residual_add_Set_residual(XAttention_residual_add *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAttention_residual_add_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_RESIDUAL_DATA, (u32)(Data));
    XAttention_residual_add_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_RESIDUAL_DATA + 4, (u32)(Data >> 32));
}

u64 XAttention_residual_add_Get_residual(XAttention_residual_add *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XAttention_residual_add_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_RESIDUAL_DATA);
    Data += (u64)XAttention_residual_add_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_RESIDUAL_DATA + 4) << 32;
    return Data;
}

void XAttention_residual_add_Set_attention(XAttention_residual_add *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAttention_residual_add_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_ATTENTION_DATA, (u32)(Data));
    XAttention_residual_add_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_ATTENTION_DATA + 4, (u32)(Data >> 32));
}

u64 XAttention_residual_add_Get_attention(XAttention_residual_add *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XAttention_residual_add_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_ATTENTION_DATA);
    Data += (u64)XAttention_residual_add_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_ATTENTION_DATA + 4) << 32;
    return Data;
}

void XAttention_residual_add_Set_output_r(XAttention_residual_add *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAttention_residual_add_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_OUTPUT_R_DATA, (u32)(Data));
    XAttention_residual_add_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_OUTPUT_R_DATA + 4, (u32)(Data >> 32));
}

u64 XAttention_residual_add_Get_output_r(XAttention_residual_add *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XAttention_residual_add_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_OUTPUT_R_DATA);
    Data += (u64)XAttention_residual_add_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_OUTPUT_R_DATA + 4) << 32;
    return Data;
}

void XAttention_residual_add_Set_T(XAttention_residual_add *InstancePtr, u32 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAttention_residual_add_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_T_DATA, Data);
}

u32 XAttention_residual_add_Get_T(XAttention_residual_add *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XAttention_residual_add_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_T_DATA);
    return Data;
}

void XAttention_residual_add_InterruptGlobalEnable(XAttention_residual_add *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAttention_residual_add_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_GIE, 1);
}

void XAttention_residual_add_InterruptGlobalDisable(XAttention_residual_add *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAttention_residual_add_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_GIE, 0);
}

void XAttention_residual_add_InterruptEnable(XAttention_residual_add *InstancePtr, u32 Mask) {
    u32 Register;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Register =  XAttention_residual_add_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_IER);
    XAttention_residual_add_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_IER, Register | Mask);
}

void XAttention_residual_add_InterruptDisable(XAttention_residual_add *InstancePtr, u32 Mask) {
    u32 Register;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Register =  XAttention_residual_add_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_IER);
    XAttention_residual_add_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_IER, Register & (~Mask));
}

void XAttention_residual_add_InterruptClear(XAttention_residual_add *InstancePtr, u32 Mask) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAttention_residual_add_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_ISR, Mask);
}

u32 XAttention_residual_add_InterruptGetEnabled(XAttention_residual_add *InstancePtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    return XAttention_residual_add_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_IER);
}

u32 XAttention_residual_add_InterruptGetStatus(XAttention_residual_add *InstancePtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    return XAttention_residual_add_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_RESIDUAL_ADD_CONTROL_ADDR_ISR);
}

