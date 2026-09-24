// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
/***************************** Include Files *********************************/
#include "xswiglu_mlp.h"

/************************** Function Implementation *************************/
#ifndef __linux__
int XSwiglu_mlp_CfgInitialize(XSwiglu_mlp *InstancePtr, XSwiglu_mlp_Config *ConfigPtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(ConfigPtr != NULL);

    InstancePtr->Control_BaseAddress = ConfigPtr->Control_BaseAddress;
    InstancePtr->IsReady = XIL_COMPONENT_IS_READY;

    return XST_SUCCESS;
}
#endif

void XSwiglu_mlp_Start(XSwiglu_mlp *InstancePtr) {
    u32 Data;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XSwiglu_mlp_ReadReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_AP_CTRL) & 0x80;
    XSwiglu_mlp_WriteReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_AP_CTRL, Data | 0x01);
}

u32 XSwiglu_mlp_IsDone(XSwiglu_mlp *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XSwiglu_mlp_ReadReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_AP_CTRL);
    return (Data >> 1) & 0x1;
}

u32 XSwiglu_mlp_IsIdle(XSwiglu_mlp *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XSwiglu_mlp_ReadReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_AP_CTRL);
    return (Data >> 2) & 0x1;
}

u32 XSwiglu_mlp_IsReady(XSwiglu_mlp *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XSwiglu_mlp_ReadReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_AP_CTRL);
    // check ap_start to see if the pcore is ready for next input
    return !(Data & 0x1);
}

void XSwiglu_mlp_EnableAutoRestart(XSwiglu_mlp *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XSwiglu_mlp_WriteReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_AP_CTRL, 0x80);
}

void XSwiglu_mlp_DisableAutoRestart(XSwiglu_mlp *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XSwiglu_mlp_WriteReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_AP_CTRL, 0);
}

void XSwiglu_mlp_Set_x(XSwiglu_mlp *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XSwiglu_mlp_WriteReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_X_DATA, (u32)(Data));
    XSwiglu_mlp_WriteReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_X_DATA + 4, (u32)(Data >> 32));
}

u64 XSwiglu_mlp_Get_x(XSwiglu_mlp *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XSwiglu_mlp_ReadReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_X_DATA);
    Data += (u64)XSwiglu_mlp_ReadReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_X_DATA + 4) << 32;
    return Data;
}

void XSwiglu_mlp_Set_w_gate(XSwiglu_mlp *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XSwiglu_mlp_WriteReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_W_GATE_DATA, (u32)(Data));
    XSwiglu_mlp_WriteReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_W_GATE_DATA + 4, (u32)(Data >> 32));
}

u64 XSwiglu_mlp_Get_w_gate(XSwiglu_mlp *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XSwiglu_mlp_ReadReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_W_GATE_DATA);
    Data += (u64)XSwiglu_mlp_ReadReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_W_GATE_DATA + 4) << 32;
    return Data;
}

void XSwiglu_mlp_Set_w_up(XSwiglu_mlp *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XSwiglu_mlp_WriteReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_W_UP_DATA, (u32)(Data));
    XSwiglu_mlp_WriteReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_W_UP_DATA + 4, (u32)(Data >> 32));
}

u64 XSwiglu_mlp_Get_w_up(XSwiglu_mlp *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XSwiglu_mlp_ReadReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_W_UP_DATA);
    Data += (u64)XSwiglu_mlp_ReadReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_W_UP_DATA + 4) << 32;
    return Data;
}

void XSwiglu_mlp_Set_w_down(XSwiglu_mlp *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XSwiglu_mlp_WriteReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_W_DOWN_DATA, (u32)(Data));
    XSwiglu_mlp_WriteReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_W_DOWN_DATA + 4, (u32)(Data >> 32));
}

u64 XSwiglu_mlp_Get_w_down(XSwiglu_mlp *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XSwiglu_mlp_ReadReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_W_DOWN_DATA);
    Data += (u64)XSwiglu_mlp_ReadReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_W_DOWN_DATA + 4) << 32;
    return Data;
}

void XSwiglu_mlp_Set_out_r(XSwiglu_mlp *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XSwiglu_mlp_WriteReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_OUT_R_DATA, (u32)(Data));
    XSwiglu_mlp_WriteReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_OUT_R_DATA + 4, (u32)(Data >> 32));
}

u64 XSwiglu_mlp_Get_out_r(XSwiglu_mlp *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XSwiglu_mlp_ReadReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_OUT_R_DATA);
    Data += (u64)XSwiglu_mlp_ReadReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_OUT_R_DATA + 4) << 32;
    return Data;
}

void XSwiglu_mlp_InterruptGlobalEnable(XSwiglu_mlp *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XSwiglu_mlp_WriteReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_GIE, 1);
}

void XSwiglu_mlp_InterruptGlobalDisable(XSwiglu_mlp *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XSwiglu_mlp_WriteReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_GIE, 0);
}

void XSwiglu_mlp_InterruptEnable(XSwiglu_mlp *InstancePtr, u32 Mask) {
    u32 Register;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Register =  XSwiglu_mlp_ReadReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_IER);
    XSwiglu_mlp_WriteReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_IER, Register | Mask);
}

void XSwiglu_mlp_InterruptDisable(XSwiglu_mlp *InstancePtr, u32 Mask) {
    u32 Register;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Register =  XSwiglu_mlp_ReadReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_IER);
    XSwiglu_mlp_WriteReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_IER, Register & (~Mask));
}

void XSwiglu_mlp_InterruptClear(XSwiglu_mlp *InstancePtr, u32 Mask) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XSwiglu_mlp_WriteReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_ISR, Mask);
}

u32 XSwiglu_mlp_InterruptGetEnabled(XSwiglu_mlp *InstancePtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    return XSwiglu_mlp_ReadReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_IER);
}

u32 XSwiglu_mlp_InterruptGetStatus(XSwiglu_mlp *InstancePtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    return XSwiglu_mlp_ReadReg(InstancePtr->Control_BaseAddress, XSWIGLU_MLP_CONTROL_ADDR_ISR);
}

