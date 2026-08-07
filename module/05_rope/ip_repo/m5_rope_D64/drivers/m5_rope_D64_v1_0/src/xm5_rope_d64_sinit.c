// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
#ifndef __linux__

#include "xstatus.h"
#include "xparameters.h"
#include "xm5_rope_d64.h"

extern XM5_rope_d64_Config XM5_rope_d64_ConfigTable[];

XM5_rope_d64_Config *XM5_rope_d64_LookupConfig(u16 DeviceId) {
	XM5_rope_d64_Config *ConfigPtr = NULL;

	int Index;

	for (Index = 0; Index < XPAR_XM5_ROPE_D64_NUM_INSTANCES; Index++) {
		if (XM5_rope_d64_ConfigTable[Index].DeviceId == DeviceId) {
			ConfigPtr = &XM5_rope_d64_ConfigTable[Index];
			break;
		}
	}

	return ConfigPtr;
}

int XM5_rope_d64_Initialize(XM5_rope_d64 *InstancePtr, u16 DeviceId) {
	XM5_rope_d64_Config *ConfigPtr;

	Xil_AssertNonvoid(InstancePtr != NULL);

	ConfigPtr = XM5_rope_d64_LookupConfig(DeviceId);
	if (ConfigPtr == NULL) {
		InstancePtr->IsReady = 0;
		return (XST_DEVICE_NOT_FOUND);
	}

	return XM5_rope_d64_CfgInitialize(InstancePtr, ConfigPtr);
}

#endif

