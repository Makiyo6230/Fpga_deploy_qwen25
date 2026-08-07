// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
#ifndef __linux__

#include "xstatus.h"
#include "xparameters.h"
#include "xm8_attn_d64.h"

extern XM8_attn_d64_Config XM8_attn_d64_ConfigTable[];

XM8_attn_d64_Config *XM8_attn_d64_LookupConfig(u16 DeviceId) {
	XM8_attn_d64_Config *ConfigPtr = NULL;

	int Index;

	for (Index = 0; Index < XPAR_XM8_ATTN_D64_NUM_INSTANCES; Index++) {
		if (XM8_attn_d64_ConfigTable[Index].DeviceId == DeviceId) {
			ConfigPtr = &XM8_attn_d64_ConfigTable[Index];
			break;
		}
	}

	return ConfigPtr;
}

int XM8_attn_d64_Initialize(XM8_attn_d64 *InstancePtr, u16 DeviceId) {
	XM8_attn_d64_Config *ConfigPtr;

	Xil_AssertNonvoid(InstancePtr != NULL);

	ConfigPtr = XM8_attn_d64_LookupConfig(DeviceId);
	if (ConfigPtr == NULL) {
		InstancePtr->IsReady = 0;
		return (XST_DEVICE_NOT_FOUND);
	}

	return XM8_attn_d64_CfgInitialize(InstancePtr, ConfigPtr);
}

#endif

