// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
/***************************** Include Files *********************************/
#include "xrmsnorm_layer0_prefill.h"

/************************** Function Implementation *************************/
#ifndef __linux__
int XRmsnorm_layer0_prefill_CfgInitialize(XRmsnorm_layer0_prefill *InstancePtr, XRmsnorm_layer0_prefill_Config *ConfigPtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(ConfigPtr != NULL);

    InstancePtr->Control_BaseAddress = ConfigPtr->Control_BaseAddress;
    InstancePtr->IsReady = XIL_COMPONENT_IS_READY;

    return XST_SUCCESS;
}
#endif

void XRmsnorm_layer0_prefill_Start(XRmsnorm_layer0_prefill *InstancePtr) {
    u32 Data;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XRmsnorm_layer0_prefill_ReadReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_AP_CTRL) & 0x80;
    XRmsnorm_layer0_prefill_WriteReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_AP_CTRL, Data | 0x01);
}

u32 XRmsnorm_layer0_prefill_IsDone(XRmsnorm_layer0_prefill *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XRmsnorm_layer0_prefill_ReadReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_AP_CTRL);
    return (Data >> 1) & 0x1;
}

u32 XRmsnorm_layer0_prefill_IsIdle(XRmsnorm_layer0_prefill *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XRmsnorm_layer0_prefill_ReadReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_AP_CTRL);
    return (Data >> 2) & 0x1;
}

u32 XRmsnorm_layer0_prefill_IsReady(XRmsnorm_layer0_prefill *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XRmsnorm_layer0_prefill_ReadReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_AP_CTRL);
    // check ap_start to see if the pcore is ready for next input
    return !(Data & 0x1);
}

void XRmsnorm_layer0_prefill_EnableAutoRestart(XRmsnorm_layer0_prefill *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XRmsnorm_layer0_prefill_WriteReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_AP_CTRL, 0x80);
}

void XRmsnorm_layer0_prefill_DisableAutoRestart(XRmsnorm_layer0_prefill *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XRmsnorm_layer0_prefill_WriteReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_AP_CTRL, 0);
}

void XRmsnorm_layer0_prefill_Set_input_r(XRmsnorm_layer0_prefill *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XRmsnorm_layer0_prefill_WriteReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_INPUT_R_DATA, (u32)(Data));
    XRmsnorm_layer0_prefill_WriteReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_INPUT_R_DATA + 4, (u32)(Data >> 32));
}

u64 XRmsnorm_layer0_prefill_Get_input_r(XRmsnorm_layer0_prefill *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XRmsnorm_layer0_prefill_ReadReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_INPUT_R_DATA);
    Data += (u64)XRmsnorm_layer0_prefill_ReadReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_INPUT_R_DATA + 4) << 32;
    return Data;
}

void XRmsnorm_layer0_prefill_Set_weight(XRmsnorm_layer0_prefill *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XRmsnorm_layer0_prefill_WriteReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_WEIGHT_DATA, (u32)(Data));
    XRmsnorm_layer0_prefill_WriteReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_WEIGHT_DATA + 4, (u32)(Data >> 32));
}

u64 XRmsnorm_layer0_prefill_Get_weight(XRmsnorm_layer0_prefill *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XRmsnorm_layer0_prefill_ReadReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_WEIGHT_DATA);
    Data += (u64)XRmsnorm_layer0_prefill_ReadReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_WEIGHT_DATA + 4) << 32;
    return Data;
}

void XRmsnorm_layer0_prefill_Set_output_r(XRmsnorm_layer0_prefill *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XRmsnorm_layer0_prefill_WriteReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_OUTPUT_R_DATA, (u32)(Data));
    XRmsnorm_layer0_prefill_WriteReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_OUTPUT_R_DATA + 4, (u32)(Data >> 32));
}

u64 XRmsnorm_layer0_prefill_Get_output_r(XRmsnorm_layer0_prefill *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XRmsnorm_layer0_prefill_ReadReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_OUTPUT_R_DATA);
    Data += (u64)XRmsnorm_layer0_prefill_ReadReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_OUTPUT_R_DATA + 4) << 32;
    return Data;
}

void XRmsnorm_layer0_prefill_Set_eps(XRmsnorm_layer0_prefill *InstancePtr, u32 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XRmsnorm_layer0_prefill_WriteReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_EPS_DATA, Data);
}

u32 XRmsnorm_layer0_prefill_Get_eps(XRmsnorm_layer0_prefill *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XRmsnorm_layer0_prefill_ReadReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_EPS_DATA);
    return Data;
}

void XRmsnorm_layer0_prefill_InterruptGlobalEnable(XRmsnorm_layer0_prefill *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XRmsnorm_layer0_prefill_WriteReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_GIE, 1);
}

void XRmsnorm_layer0_prefill_InterruptGlobalDisable(XRmsnorm_layer0_prefill *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XRmsnorm_layer0_prefill_WriteReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_GIE, 0);
}

void XRmsnorm_layer0_prefill_InterruptEnable(XRmsnorm_layer0_prefill *InstancePtr, u32 Mask) {
    u32 Register;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Register =  XRmsnorm_layer0_prefill_ReadReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_IER);
    XRmsnorm_layer0_prefill_WriteReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_IER, Register | Mask);
}

void XRmsnorm_layer0_prefill_InterruptDisable(XRmsnorm_layer0_prefill *InstancePtr, u32 Mask) {
    u32 Register;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Register =  XRmsnorm_layer0_prefill_ReadReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_IER);
    XRmsnorm_layer0_prefill_WriteReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_IER, Register & (~Mask));
}

void XRmsnorm_layer0_prefill_InterruptClear(XRmsnorm_layer0_prefill *InstancePtr, u32 Mask) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XRmsnorm_layer0_prefill_WriteReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_ISR, Mask);
}

u32 XRmsnorm_layer0_prefill_InterruptGetEnabled(XRmsnorm_layer0_prefill *InstancePtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    return XRmsnorm_layer0_prefill_ReadReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_IER);
}

u32 XRmsnorm_layer0_prefill_InterruptGetStatus(XRmsnorm_layer0_prefill *InstancePtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    return XRmsnorm_layer0_prefill_ReadReg(InstancePtr->Control_BaseAddress, XRMSNORM_LAYER0_PREFILL_CONTROL_ADDR_ISR);
}

