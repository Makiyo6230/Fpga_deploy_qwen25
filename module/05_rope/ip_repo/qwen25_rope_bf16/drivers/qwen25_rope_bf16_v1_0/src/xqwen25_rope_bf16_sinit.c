// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
#ifndef __linux__

#include "xstatus.h"
#include "xparameters.h"
#include "xqwen25_rope_bf16.h"

extern XQwen25_rope_bf16_Config XQwen25_rope_bf16_ConfigTable[];

XQwen25_rope_bf16_Config *XQwen25_rope_bf16_LookupConfig(u16 DeviceId) {
	XQwen25_rope_bf16_Config *ConfigPtr = NULL;

	int Index;

	for (Index = 0; Index < XPAR_XQWEN25_ROPE_BF16_NUM_INSTANCES; Index++) {
		if (XQwen25_rope_bf16_ConfigTable[Index].DeviceId == DeviceId) {
			ConfigPtr = &XQwen25_rope_bf16_ConfigTable[Index];
			break;
		}
	}

	return ConfigPtr;
}

int XQwen25_rope_bf16_Initialize(XQwen25_rope_bf16 *InstancePtr, u16 DeviceId) {
	XQwen25_rope_bf16_Config *ConfigPtr;

	Xil_AssertNonvoid(InstancePtr != NULL);

	ConfigPtr = XQwen25_rope_bf16_LookupConfig(DeviceId);
	if (ConfigPtr == NULL) {
		InstancePtr->IsReady = 0;
		return (XST_DEVICE_NOT_FOUND);
	}

	return XQwen25_rope_bf16_CfgInitialize(InstancePtr, ConfigPtr);
}

#endif

