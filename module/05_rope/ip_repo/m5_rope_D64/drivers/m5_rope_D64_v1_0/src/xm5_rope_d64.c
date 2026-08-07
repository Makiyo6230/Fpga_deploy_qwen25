// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
/***************************** Include Files *********************************/
#include "xm5_rope_d64.h"

/************************** Function Implementation *************************/
#ifndef __linux__
int XM5_rope_d64_CfgInitialize(XM5_rope_d64 *InstancePtr, XM5_rope_d64_Config *ConfigPtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(ConfigPtr != NULL);

    InstancePtr->Control_BaseAddress = ConfigPtr->Control_BaseAddress;
    InstancePtr->IsReady = XIL_COMPONENT_IS_READY;

    return XST_SUCCESS;
}
#endif

void XM5_rope_d64_Set_q_states(XM5_rope_d64 *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XM5_rope_d64_WriteReg(InstancePtr->Control_BaseAddress, XM5_ROPE_D64_CONTROL_ADDR_Q_STATES_DATA, (u32)(Data));
    XM5_rope_d64_WriteReg(InstancePtr->Control_BaseAddress, XM5_ROPE_D64_CONTROL_ADDR_Q_STATES_DATA + 4, (u32)(Data >> 32));
}

u64 XM5_rope_d64_Get_q_states(XM5_rope_d64 *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XM5_rope_d64_ReadReg(InstancePtr->Control_BaseAddress, XM5_ROPE_D64_CONTROL_ADDR_Q_STATES_DATA);
    Data += (u64)XM5_rope_d64_ReadReg(InstancePtr->Control_BaseAddress, XM5_ROPE_D64_CONTROL_ADDR_Q_STATES_DATA + 4) << 32;
    return Data;
}

void XM5_rope_d64_Set_k_states(XM5_rope_d64 *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XM5_rope_d64_WriteReg(InstancePtr->Control_BaseAddress, XM5_ROPE_D64_CONTROL_ADDR_K_STATES_DATA, (u32)(Data));
    XM5_rope_d64_WriteReg(InstancePtr->Control_BaseAddress, XM5_ROPE_D64_CONTROL_ADDR_K_STATES_DATA + 4, (u32)(Data >> 32));
}

u64 XM5_rope_d64_Get_k_states(XM5_rope_d64 *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XM5_rope_d64_ReadReg(InstancePtr->Control_BaseAddress, XM5_ROPE_D64_CONTROL_ADDR_K_STATES_DATA);
    Data += (u64)XM5_rope_d64_ReadReg(InstancePtr->Control_BaseAddress, XM5_ROPE_D64_CONTROL_ADDR_K_STATES_DATA + 4) << 32;
    return Data;
}

void XM5_rope_d64_Set_q_proj(XM5_rope_d64 *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XM5_rope_d64_WriteReg(InstancePtr->Control_BaseAddress, XM5_ROPE_D64_CONTROL_ADDR_Q_PROJ_DATA, (u32)(Data));
    XM5_rope_d64_WriteReg(InstancePtr->Control_BaseAddress, XM5_ROPE_D64_CONTROL_ADDR_Q_PROJ_DATA + 4, (u32)(Data >> 32));
}

u64 XM5_rope_d64_Get_q_proj(XM5_rope_d64 *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XM5_rope_d64_ReadReg(InstancePtr->Control_BaseAddress, XM5_ROPE_D64_CONTROL_ADDR_Q_PROJ_DATA);
    Data += (u64)XM5_rope_d64_ReadReg(InstancePtr->Control_BaseAddress, XM5_ROPE_D64_CONTROL_ADDR_Q_PROJ_DATA + 4) << 32;
    return Data;
}

void XM5_rope_d64_Set_k_proj(XM5_rope_d64 *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XM5_rope_d64_WriteReg(InstancePtr->Control_BaseAddress, XM5_ROPE_D64_CONTROL_ADDR_K_PROJ_DATA, (u32)(Data));
    XM5_rope_d64_WriteReg(InstancePtr->Control_BaseAddress, XM5_ROPE_D64_CONTROL_ADDR_K_PROJ_DATA + 4, (u32)(Data >> 32));
}

u64 XM5_rope_d64_Get_k_proj(XM5_rope_d64 *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XM5_rope_d64_ReadReg(InstancePtr->Control_BaseAddress, XM5_ROPE_D64_CONTROL_ADDR_K_PROJ_DATA);
    Data += (u64)XM5_rope_d64_ReadReg(InstancePtr->Control_BaseAddress, XM5_ROPE_D64_CONTROL_ADDR_K_PROJ_DATA + 4) << 32;
    return Data;
}

void XM5_rope_d64_Set_rope_cos(XM5_rope_d64 *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XM5_rope_d64_WriteReg(InstancePtr->Control_BaseAddress, XM5_ROPE_D64_CONTROL_ADDR_ROPE_COS_DATA, (u32)(Data));
    XM5_rope_d64_WriteReg(InstancePtr->Control_BaseAddress, XM5_ROPE_D64_CONTROL_ADDR_ROPE_COS_DATA + 4, (u32)(Data >> 32));
}

u64 XM5_rope_d64_Get_rope_cos(XM5_rope_d64 *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XM5_rope_d64_ReadReg(InstancePtr->Control_BaseAddress, XM5_ROPE_D64_CONTROL_ADDR_ROPE_COS_DATA);
    Data += (u64)XM5_rope_d64_ReadReg(InstancePtr->Control_BaseAddress, XM5_ROPE_D64_CONTROL_ADDR_ROPE_COS_DATA + 4) << 32;
    return Data;
}

void XM5_rope_d64_Set_rope_sin(XM5_rope_d64 *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XM5_rope_d64_WriteReg(InstancePtr->Control_BaseAddress, XM5_ROPE_D64_CONTROL_ADDR_ROPE_SIN_DATA, (u32)(Data));
    XM5_rope_d64_WriteReg(InstancePtr->Control_BaseAddress, XM5_ROPE_D64_CONTROL_ADDR_ROPE_SIN_DATA + 4, (u32)(Data >> 32));
}

u64 XM5_rope_d64_Get_rope_sin(XM5_rope_d64 *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XM5_rope_d64_ReadReg(InstancePtr->Control_BaseAddress, XM5_ROPE_D64_CONTROL_ADDR_ROPE_SIN_DATA);
    Data += (u64)XM5_rope_d64_ReadReg(InstancePtr->Control_BaseAddress, XM5_ROPE_D64_CONTROL_ADDR_ROPE_SIN_DATA + 4) << 32;
    return Data;
}

