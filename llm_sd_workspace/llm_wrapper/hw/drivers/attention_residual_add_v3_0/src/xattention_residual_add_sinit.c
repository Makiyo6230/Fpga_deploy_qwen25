// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
#ifndef __linux__

#include "xstatus.h"
#include "xparameters.h"
#include "xattention_residual_add.h"

extern XAttention_residual_add_Config XAttention_residual_add_ConfigTable[];

XAttention_residual_add_Config *XAttention_residual_add_LookupConfig(u16 DeviceId) {
	XAttention_residual_add_Config *ConfigPtr = NULL;

	int Index;

	for (Index = 0; Index < XPAR_XATTENTION_RESIDUAL_ADD_NUM_INSTANCES; Index++) {
		if (XAttention_residual_add_ConfigTable[Index].DeviceId == DeviceId) {
			ConfigPtr = &XAttention_residual_add_ConfigTable[Index];
			break;
		}
	}

	return ConfigPtr;
}

int XAttention_residual_add_Initialize(XAttention_residual_add *InstancePtr, u16 DeviceId) {
	XAttention_residual_add_Config *ConfigPtr;

	Xil_AssertNonvoid(InstancePtr != NULL);

	ConfigPtr = XAttention_residual_add_LookupConfig(DeviceId);
	if (ConfigPtr == NULL) {
		InstancePtr->IsReady = 0;
		return (XST_DEVICE_NOT_FOUND);
	}

	return XAttention_residual_add_CfgInitialize(InstancePtr, ConfigPtr);
}

#endif

