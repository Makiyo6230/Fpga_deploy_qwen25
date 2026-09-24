// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
/***************************** Include Files *********************************/
#include "xqkv_proj.h"

/************************** Function Implementation *************************/
#ifndef __linux__
int XQkv_proj_CfgInitialize(XQkv_proj *InstancePtr, XQkv_proj_Config *ConfigPtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(ConfigPtr != NULL);

    InstancePtr->Control_BaseAddress = ConfigPtr->Control_BaseAddress;
    InstancePtr->IsReady = XIL_COMPONENT_IS_READY;

    return XST_SUCCESS;
}
#endif

void XQkv_proj_Start(XQkv_proj *InstancePtr) {
    u32 Data;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_AP_CTRL) & 0x80;
    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_AP_CTRL, Data | 0x01);
}

u32 XQkv_proj_IsDone(XQkv_proj *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_AP_CTRL);
    return (Data >> 1) & 0x1;
}

u32 XQkv_proj_IsIdle(XQkv_proj *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_AP_CTRL);
    return (Data >> 2) & 0x1;
}

u32 XQkv_proj_IsReady(XQkv_proj *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_AP_CTRL);
    // check ap_start to see if the pcore is ready for next input
    return !(Data & 0x1);
}

void XQkv_proj_EnableAutoRestart(XQkv_proj *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_AP_CTRL, 0x80);
}

void XQkv_proj_DisableAutoRestart(XQkv_proj *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_AP_CTRL, 0);
}

void XQkv_proj_Set_x(XQkv_proj *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_X_DATA, (u32)(Data));
    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_X_DATA + 4, (u32)(Data >> 32));
}

u64 XQkv_proj_Get_x(XQkv_proj *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_X_DATA);
    Data += (u64)XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_X_DATA + 4) << 32;
    return Data;
}

void XQkv_proj_Set_Wq(XQkv_proj *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_WQ_DATA, (u32)(Data));
    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_WQ_DATA + 4, (u32)(Data >> 32));
}

u64 XQkv_proj_Get_Wq(XQkv_proj *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_WQ_DATA);
    Data += (u64)XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_WQ_DATA + 4) << 32;
    return Data;
}

void XQkv_proj_Set_bq(XQkv_proj *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_BQ_DATA, (u32)(Data));
    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_BQ_DATA + 4, (u32)(Data >> 32));
}

u64 XQkv_proj_Get_bq(XQkv_proj *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_BQ_DATA);
    Data += (u64)XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_BQ_DATA + 4) << 32;
    return Data;
}

void XQkv_proj_Set_Wk(XQkv_proj *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_WK_DATA, (u32)(Data));
    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_WK_DATA + 4, (u32)(Data >> 32));
}

u64 XQkv_proj_Get_Wk(XQkv_proj *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_WK_DATA);
    Data += (u64)XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_WK_DATA + 4) << 32;
    return Data;
}

void XQkv_proj_Set_bk(XQkv_proj *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_BK_DATA, (u32)(Data));
    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_BK_DATA + 4, (u32)(Data >> 32));
}

u64 XQkv_proj_Get_bk(XQkv_proj *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_BK_DATA);
    Data += (u64)XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_BK_DATA + 4) << 32;
    return Data;
}

void XQkv_proj_Set_Wv(XQkv_proj *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_WV_DATA, (u32)(Data));
    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_WV_DATA + 4, (u32)(Data >> 32));
}

u64 XQkv_proj_Get_Wv(XQkv_proj *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_WV_DATA);
    Data += (u64)XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_WV_DATA + 4) << 32;
    return Data;
}

void XQkv_proj_Set_bv(XQkv_proj *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_BV_DATA, (u32)(Data));
    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_BV_DATA + 4, (u32)(Data >> 32));
}

u64 XQkv_proj_Get_bv(XQkv_proj *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_BV_DATA);
    Data += (u64)XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_BV_DATA + 4) << 32;
    return Data;
}

void XQkv_proj_Set_q(XQkv_proj *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_Q_DATA, (u32)(Data));
    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_Q_DATA + 4, (u32)(Data >> 32));
}

u64 XQkv_proj_Get_q(XQkv_proj *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_Q_DATA);
    Data += (u64)XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_Q_DATA + 4) << 32;
    return Data;
}

void XQkv_proj_Set_k(XQkv_proj *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_K_DATA, (u32)(Data));
    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_K_DATA + 4, (u32)(Data >> 32));
}

u64 XQkv_proj_Get_k(XQkv_proj *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_K_DATA);
    Data += (u64)XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_K_DATA + 4) << 32;
    return Data;
}

void XQkv_proj_Set_v(XQkv_proj *InstancePtr, u64 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_V_DATA, (u32)(Data));
    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_V_DATA + 4, (u32)(Data >> 32));
}

u64 XQkv_proj_Get_v(XQkv_proj *InstancePtr) {
    u64 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_V_DATA);
    Data += (u64)XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_V_DATA + 4) << 32;
    return Data;
}

void XQkv_proj_Set_T(XQkv_proj *InstancePtr, u32 Data) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_T_DATA, Data);
}

u32 XQkv_proj_Get_T(XQkv_proj *InstancePtr) {
    u32 Data;

    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Data = XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_T_DATA);
    return Data;
}

void XQkv_proj_InterruptGlobalEnable(XQkv_proj *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_GIE, 1);
}

void XQkv_proj_InterruptGlobalDisable(XQkv_proj *InstancePtr) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_GIE, 0);
}

void XQkv_proj_InterruptEnable(XQkv_proj *InstancePtr, u32 Mask) {
    u32 Register;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Register =  XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_IER);
    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_IER, Register | Mask);
}

void XQkv_proj_InterruptDisable(XQkv_proj *InstancePtr, u32 Mask) {
    u32 Register;

    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    Register =  XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_IER);
    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_IER, Register & (~Mask));
}

void XQkv_proj_InterruptClear(XQkv_proj *InstancePtr, u32 Mask) {
    Xil_AssertVoid(InstancePtr != NULL);
    Xil_AssertVoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    XQkv_proj_WriteReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_ISR, Mask);
}

u32 XQkv_proj_InterruptGetEnabled(XQkv_proj *InstancePtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    return XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_IER);
}

u32 XQkv_proj_InterruptGetStatus(XQkv_proj *InstancePtr) {
    Xil_AssertNonvoid(InstancePtr != NULL);
    Xil_AssertNonvoid(InstancePtr->IsReady == XIL_COMPONENT_IS_READY);

    return XQkv_proj_ReadReg(InstancePtr->Control_BaseAddress, XQKV_PROJ_CONTROL_ADDR_ISR);
}

