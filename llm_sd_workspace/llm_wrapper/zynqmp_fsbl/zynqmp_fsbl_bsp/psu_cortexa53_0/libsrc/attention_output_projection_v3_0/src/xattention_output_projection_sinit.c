// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
#ifndef __linux__

#include "xstatus.h"
#include "xparameters.h"
#include "xattention_output_projection.h"

extern XAttention_output_projection_Config XAttention_output_projection_ConfigTable[];

XAttention_output_projection_Config *XAttention_output_projection_LookupConfig(u16 DeviceId) {
	XAttention_output_projection_Config *ConfigPtr = NULL;

	int Index;

	for (Index = 0; Index < XPAR_XATTENTION_OUTPUT_PROJECTION_NUM_INSTANCES; Index++) {
		if (XAttention_output_projection_ConfigTable[Index].DeviceId == DeviceId) {
			ConfigPtr = &XAttention_output_projection_ConfigTable[Index];
			break;
		}
	}

	return ConfigPtr;
}

int XAttention_output_projection_Initialize(XAttention_output_projection *InstancePtr, u16 DeviceId) {
	XAttention_output_projection_Config *ConfigPtr;

	Xil_AssertNonvoid(InstancePtr != NULL);

	ConfigPtr = XAttention_output_projection_LookupConfig(DeviceId);
	if (ConfigPtr == NULL) {
		InstancePtr->IsReady = 0;
		return (XST_DEVICE_NOT_FOUND);
	}

	return XAttention_output_projection_CfgInitialize(InstancePtr, ConfigPtr);
}

#endif

