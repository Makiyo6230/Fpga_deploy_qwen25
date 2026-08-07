// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
/***************************** Include Files *********************************/
#include "xm8_attn_d64.h"

/************************** Function Implementation *************************/
#ifndef __linux__
int XM8_attn_d64_CfgInitialize(XM8_attn_d64 *InstancePtr, XM8_attn_d64_Config *ConfigPtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(ConfigPtr != NULL);

    InstancePtr->Control_BaseAddress = ConfigPtr->Control_BaseAddress;
    InstancePtr->IsReady = XIL_COMPONENT_IS_READY;

    return XST_SUCCESS;
}
#endif

void XM8_attn_d64_Set_attn_output(XM8_attn_d64 *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XM8_attn_d64_WriteReg(InstancePtr->Control_BaseAddress, XM8_ATTN_D64_CONTROL_ADDR_ATTN_OUTPUT_DATA, (u32)(Data));
    XM8_attn_d64_WriteReg(InstancePtr->Control_BaseAddress, XM8_ATTN_D64_CONTROL_ADDR_ATTN_OUTPUT_DATA + 4, (u32)(Data >> 32));
}

u64 XM8_attn_d64_Get_attn_output(XM8_attn_d64 *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XM8_attn_d64_ReadReg(InstancePtr->Control_BaseAddress, XM8_ATTN_D64_CONTROL_ADDR_ATTN_OUTPUT_DATA);
    Data += (u64)XM8_attn_d64_ReadReg(InstancePtr->Control_BaseAddress, XM8_ATTN_D64_CONTROL_ADDR_ATTN_OUTPUT_DATA + 4) << 32;
    return Data;
}

void XM8_attn_d64_Set_attn_weights(XM8_attn_d64 *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XM8_attn_d64_WriteReg(InstancePtr->Control_BaseAddress, XM8_ATTN_D64_CONTROL_ADDR_ATTN_WEIGHTS_DATA, (u32)(Data));
    XM8_attn_d64_WriteReg(InstancePtr->Control_BaseAddress, XM8_ATTN_D64_CONTROL_ADDR_ATTN_WEIGHTS_DATA + 4, (u32)(Data >> 32));
}

u64 XM8_attn_d64_Get_attn_weights(XM8_attn_d64 *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XM8_attn_d64_ReadReg(InstancePtr->Control_BaseAddress, XM8_ATTN_D64_CONTROL_ADDR_ATTN_WEIGHTS_DATA);
    Data += (u64)XM8_attn_d64_ReadReg(InstancePtr->Control_BaseAddress, XM8_ATTN_D64_CONTROL_ADDR_ATTN_WEIGHTS_DATA + 4) << 32;
    return Data;
}

void XM8_attn_d64_Set_in_q(XM8_attn_d64 *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XM8_attn_d64_WriteReg(InstancePtr->Control_BaseAddress, XM8_ATTN_D64_CONTROL_ADDR_IN_Q_DATA, (u32)(Data));
    XM8_attn_d64_WriteReg(InstancePtr->Control_BaseAddress, XM8_ATTN_D64_CONTROL_ADDR_IN_Q_DATA + 4, (u32)(Data >> 32));
}

u64 XM8_attn_d64_Get_in_q(XM8_attn_d64 *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XM8_attn_d64_ReadReg(InstancePtr->Control_BaseAddress, XM8_ATTN_D64_CONTROL_ADDR_IN_Q_DATA);
    Data += (u64)XM8_attn_d64_ReadReg(InstancePtr->Control_BaseAddress, XM8_ATTN_D64_CONTROL_ADDR_IN_Q_DATA + 4) << 32;
    return Data;
}

void XM8_attn_d64_Set_in_k(XM8_attn_d64 *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XM8_attn_d64_WriteReg(InstancePtr->Control_BaseAddress, XM8_ATTN_D64_CONTROL_ADDR_IN_K_DATA, (u32)(Data));
    XM8_attn_d64_WriteReg(InstancePtr->Control_BaseAddress, XM8_ATTN_D64_CONTROL_ADDR_IN_K_DATA + 4, (u32)(Data >> 32));
}

u64 XM8_attn_d64_Get_in_k(XM8_attn_d64 *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XM8_attn_d64_ReadReg(InstancePtr->Control_BaseAddress, XM8_ATTN_D64_CONTROL_ADDR_IN_K_DATA);
    Data += (u64)XM8_attn_d64_ReadReg(InstancePtr->Control_BaseAddress, XM8_ATTN_D64_CONTROL_ADDR_IN_K_DATA + 4) << 32;
    return Data;
}

void XM8_attn_d64_Set_in_v(XM8_attn_d64 *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XM8_attn_d64_WriteReg(InstancePtr->Control_BaseAddress, XM8_ATTN_D64_CONTROL_ADDR_IN_V_DATA, (u32)(Data));
    XM8_attn_d64_WriteReg(InstancePtr->Control_BaseAddress, XM8_ATTN_D64_CONTROL_ADDR_IN_V_DATA + 4, (u32)(Data >> 32));
}

u64 XM8_attn_d64_Get_in_v(XM8_attn_d64 *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XM8_attn_d64_ReadReg(InstancePtr->Control_BaseAddress, XM8_ATTN_D64_CONTROL_ADDR_IN_V_DATA);
    Data += (u64)XM8_attn_d64_ReadReg(InstancePtr->Control_BaseAddress, XM8_ATTN_D64_CONTROL_ADDR_IN_V_DATA + 4) << 32;
    return Data;
}

