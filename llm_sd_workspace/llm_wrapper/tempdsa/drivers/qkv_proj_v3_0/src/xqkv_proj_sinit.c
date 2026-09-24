// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
#ifndef __linux__

#include "xstatus.h"
#include "xparameters.h"
#include "xqkv_proj.h"

extern XQkv_proj_Config XQkv_proj_ConfigTable[];

XQkv_proj_Config *XQkv_proj_LookupConfig(u16 DeviceId) {
	XQkv_proj_Config *ConfigPtr = NULL;

	int Index;

	for (Index = 0; Index < XPAR_XQKV_PROJ_NUM_INSTANCES; Index++) {
		if (XQkv_proj_ConfigTable[Index].DeviceId == DeviceId) {
			ConfigPtr = &XQkv_proj_ConfigTable[Index];
			break;
		}
	}

	return ConfigPtr;
}

int XQkv_proj_Initialize(XQkv_proj *InstancePtr, u16 DeviceId) {
	XQkv_proj_Config *ConfigPtr;

	Xil_AssertNonvoid(InstancePtr != NULL);

	ConfigPtr = XQkv_proj_LookupConfig(DeviceId);
	if (ConfigPtr == NULL) {
		InstancePtr->IsReady = 0;
		return (XST_DEVICE_NOT_FOUND);
	}

	return XQkv_proj_CfgInitialize(InstancePtr, ConfigPtr);
}

#endif

