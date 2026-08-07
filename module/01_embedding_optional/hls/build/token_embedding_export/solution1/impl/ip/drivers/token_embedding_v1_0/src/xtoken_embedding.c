// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
/***************************** Include Files *********************************/
#include "xtoken_embedding.h"

/************************** Function Implementation *************************/
#ifndef __linux__
int XToken_embedding_CfgInitialize(XToken_embedding *InstancePtr, XToken_embedding_Config *ConfigPtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(ConfigPtr != NULL);

    InstancePtr->Control_BaseAddress = ConfigPtr->Control_BaseAddress;
    InstancePtr->IsReady = XIL_COMPONENT_IS_READY;

    return XST_SUCCESS;
}
#endif

void XToken_embedding_Start(XToken_embedding *InstancePtr) {
    u32 Data;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XToken_embedding_ReadReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_AP_CTRL) & 0x80;
    XToken_embedding_WriteReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_AP_CTRL, Data | 0x01);
}

u32 XToken_embedding_IsDone(XToken_embedding *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XToken_embedding_ReadReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_AP_CTRL);
    return (Data >> 1) & 0x1;
}

u32 XToken_embedding_IsIdle(XToken_embedding *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XToken_embedding_ReadReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_AP_CTRL);
    return (Data >> 2) & 0x1;
}

u32 XToken_embedding_IsReady(XToken_embedding *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XToken_embedding_ReadReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_AP_CTRL);
    // check ap_start to see if the pcore is ready for next input
    return !(Data & 0x1);
}

void XToken_embedding_EnableAutoRestart(XToken_embedding *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XToken_embedding_WriteReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_AP_CTRL, 0x80);
}

void XToken_embedding_DisableAutoRestart(XToken_embedding *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XToken_embedding_WriteReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_AP_CTRL, 0);
}

void XToken_embedding_Set_input_ids(XToken_embedding *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XToken_embedding_WriteReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_INPUT_IDS_DATA, (u32)(Data));
    XToken_embedding_WriteReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_INPUT_IDS_DATA + 4, (u32)(Data >> 32));
}

u64 XToken_embedding_Get_input_ids(XToken_embedding *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XToken_embedding_ReadReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_INPUT_IDS_DATA);
    Data += (u64)XToken_embedding_ReadReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_INPUT_IDS_DATA + 4) << 32;
    return Data;
}

void XToken_embedding_Set_embedding_table(XToken_embedding *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XToken_embedding_WriteReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_EMBEDDING_TABLE_DATA, (u32)(Data));
    XToken_embedding_WriteReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_EMBEDDING_TABLE_DATA + 4, (u32)(Data >> 32));
}

u64 XToken_embedding_Get_embedding_table(XToken_embedding *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XToken_embedding_ReadReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_EMBEDDING_TABLE_DATA);
    Data += (u64)XToken_embedding_ReadReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_EMBEDDING_TABLE_DATA + 4) << 32;
    return Data;
}

void XToken_embedding_Set_output_r(XToken_embedding *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XToken_embedding_WriteReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_OUTPUT_R_DATA, (u32)(Data));
    XToken_embedding_WriteReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_OUTPUT_R_DATA + 4, (u32)(Data >> 32));
}

u64 XToken_embedding_Get_output_r(XToken_embedding *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XToken_embedding_ReadReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_OUTPUT_R_DATA);
    Data += (u64)XToken_embedding_ReadReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_OUTPUT_R_DATA + 4) << 32;
    return Data;
}

void XToken_embedding_Set_token_count(XToken_embedding *InstancePtr, u32 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XToken_embedding_WriteReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_TOKEN_COUNT_DATA, Data);
}

u32 XToken_embedding_Get_token_count(XToken_embedding *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XToken_embedding_ReadReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_TOKEN_COUNT_DATA);
    return Data;
}

void XToken_embedding_Set_hidden_size(XToken_embedding *InstancePtr, u32 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XToken_embedding_WriteReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_HIDDEN_SIZE_DATA, Data);
}

u32 XToken_embedding_Get_hidden_size(XToken_embedding *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XToken_embedding_ReadReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_HIDDEN_SIZE_DATA);
    return Data;
}

void XToken_embedding_Set_vocab_size(XToken_embedding *InstancePtr, u32 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XToken_embedding_WriteReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_VOCAB_SIZE_DATA, Data);
}

u32 XToken_embedding_Get_vocab_size(XToken_embedding *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XToken_embedding_ReadReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_VOCAB_SIZE_DATA);
    return Data;
}

u32 XToken_embedding_Get_status(XToken_embedding *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XToken_embedding_ReadReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_STATUS_DATA);
    return Data;
}

u32 XToken_embedding_Get_status_vld(XToken_embedding *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XToken_embedding_ReadReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_STATUS_CTRL);
    return Data & 0x1;
}

void XToken_embedding_InterruptGlobalEnable(XToken_embedding *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XToken_embedding_WriteReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_GIE, 1);
}

void XToken_embedding_InterruptGlobalDisable(XToken_embedding *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XToken_embedding_WriteReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_GIE, 0);
}

void XToken_embedding_InterruptEnable(XToken_embedding *InstancePtr, u32 Mask) {
    u32 Register;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Register =  XToken_embedding_ReadReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_IER);
    XToken_embedding_WriteReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_IER, Register | Mask);
}

void XToken_embedding_InterruptDisable(XToken_embedding *InstancePtr, u32 Mask) {
    u32 Register;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Register =  XToken_embedding_ReadReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_IER);
    XToken_embedding_WriteReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_IER, Register & (~Mask));
}

void XToken_embedding_InterruptClear(XToken_embedding *InstancePtr, u32 Mask) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XToken_embedding_WriteReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_ISR, Mask);
}

u32 XToken_embedding_InterruptGetEnabled(XToken_embedding *InstancePtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    return XToken_embedding_ReadReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_IER);
}

u32 XToken_embedding_InterruptGetStatus(XToken_embedding *InstancePtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    return XToken_embedding_ReadReg(InstancePtr->Control_BaseAddress, XTOKEN_EMBEDDING_CONTROL_ADDR_ISR);
}

