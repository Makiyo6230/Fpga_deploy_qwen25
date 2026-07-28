// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
#ifndef __linux__

#include "xstatus.h"
#include "xparameters.h"
#include "xswiglu_mlp.h"

extern XSwiglu_mlp_Config XSwiglu_mlp_ConfigTable[];

XSwiglu_mlp_Config *XSwiglu_mlp_LookupConfig(u16 DeviceId) {
	XSwiglu_mlp_Config *ConfigPtr = NULL;

	int Index;

	for (Index = 0; Index < XPAR_XSWIGLU_MLP_NUM_INSTANCES; Index++) {
		if (XSwiglu_mlp_ConfigTable[Index].DeviceId == DeviceId) {
			ConfigPtr = &XSwiglu_mlp_ConfigTable[Index];
			break;
		}
	}

	return ConfigPtr;
}

int XSwiglu_mlp_Initialize(XSwiglu_mlp *InstancePtr, u16 DeviceId) {
	XSwiglu_mlp_Config *ConfigPtr;

	Xil_AssertNonvoid(InstancePtr != NULL);

	ConfigPtr = XSwiglu_mlp_LookupConfig(DeviceId);
	if (ConfigPtr == NULL) {
		InstancePtr->IsReady = 0;
		return (XST_DEVICE_NOT_FOUND);
	}

	return XSwiglu_mlp_CfgInitialize(InstancePtr, ConfigPtr);
}

#endif

