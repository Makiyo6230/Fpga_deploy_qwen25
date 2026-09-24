// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
/***************************** Include Files *********************************/
#include "xattention_output_projection.h"

/************************** Function Implementation *************************/
#ifndef __linux__
int XAttention_output_projection_CfgInitialize(XAttention_output_projection *InstancePtr, XAttention_output_projection_Config *ConfigPtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(ConfigPtr != NULL);

    InstancePtr->Control_BaseAddress = ConfigPtr->Control_BaseAddress;
    InstancePtr->IsReady = XIL_COMPONENT_IS_READY;

    return XST_SUCCESS;
}
#endif

void XAttention_output_projection_Start(XAttention_output_projection *InstancePtr) {
    u32 Data;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XAttention_output_projection_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_AP_CTRL) & 0x80;
    XAttention_output_projection_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_AP_CTRL, Data | 0x01);
}

u32 XAttention_output_projection_IsDone(XAttention_output_projection *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XAttention_output_projection_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_AP_CTRL);
    return (Data >> 1) & 0x1;
}

u32 XAttention_output_projection_IsIdle(XAttention_output_projection *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XAttention_output_projection_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_AP_CTRL);
    return (Data >> 2) & 0x1;
}

u32 XAttention_output_projection_IsReady(XAttention_output_projection *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XAttention_output_projection_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_AP_CTRL);
    // check ap_start to see if the pcore is ready for next input
    return !(Data & 0x1);
}

void XAttention_output_projection_EnableAutoRestart(XAttention_output_projection *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAttention_output_projection_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_AP_CTRL, 0x80);
}

void XAttention_output_projection_DisableAutoRestart(XAttention_output_projection *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAttention_output_projection_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_AP_CTRL, 0);
}

void XAttention_output_projection_Set_x(XAttention_output_projection *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAttention_output_projection_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_X_DATA, (u32)(Data));
    XAttention_output_projection_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_X_DATA + 4, (u32)(Data >> 32));
}

u64 XAttention_output_projection_Get_x(XAttention_output_projection *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XAttention_output_projection_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_X_DATA);
    Data += (u64)XAttention_output_projection_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_X_DATA + 4) << 32;
    return Data;
}

void XAttention_output_projection_Set_weight(XAttention_output_projection *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAttention_output_projection_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_WEIGHT_DATA, (u32)(Data));
    XAttention_output_projection_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_WEIGHT_DATA + 4, (u32)(Data >> 32));
}

u64 XAttention_output_projection_Get_weight(XAttention_output_projection *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XAttention_output_projection_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_WEIGHT_DATA);
    Data += (u64)XAttention_output_projection_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_WEIGHT_DATA + 4) << 32;
    return Data;
}

void XAttention_output_projection_Set_y(XAttention_output_projection *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAttention_output_projection_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_Y_DATA, (u32)(Data));
    XAttention_output_projection_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_Y_DATA + 4, (u32)(Data >> 32));
}

u64 XAttention_output_projection_Get_y(XAttention_output_projection *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XAttention_output_projection_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_Y_DATA);
    Data += (u64)XAttention_output_projection_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_Y_DATA + 4) << 32;
    return Data;
}

void XAttention_output_projection_Set_T(XAttention_output_projection *InstancePtr, u32 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAttention_output_projection_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_T_DATA, Data);
}

u32 XAttention_output_projection_Get_T(XAttention_output_projection *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XAttention_output_projection_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_T_DATA);
    return Data;
}

void XAttention_output_projection_InterruptGlobalEnable(XAttention_output_projection *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAttention_output_projection_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_GIE, 1);
}

void XAttention_output_projection_InterruptGlobalDisable(XAttention_output_projection *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAttention_output_projection_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_GIE, 0);
}

void XAttention_output_projection_InterruptEnable(XAttention_output_projection *InstancePtr, u32 Mask) {
    u32 Register;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Register =  XAttention_output_projection_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_IER);
    XAttention_output_projection_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_IER, Register | Mask);
}

void XAttention_output_projection_InterruptDisable(XAttention_output_projection *InstancePtr, u32 Mask) {
    u32 Register;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Register =  XAttention_output_projection_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_IER);
    XAttention_output_projection_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_IER, Register & (~Mask));
}

void XAttention_output_projection_InterruptClear(XAttention_output_projection *InstancePtr, u32 Mask) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XAttention_output_projection_WriteReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_ISR, Mask);
}

u32 XAttention_output_projection_InterruptGetEnabled(XAttention_output_projection *InstancePtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    return XAttention_output_projection_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_IER);
}

u32 XAttention_output_projection_InterruptGetStatus(XAttention_output_projection *InstancePtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    return XAttention_output_projection_ReadReg(InstancePtr->Control_BaseAddress, XATTENTION_OUTPUT_PROJECTION_CONTROL_ADDR_ISR);
}

