// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
#ifndef __linux__

#include "xstatus.h"
#include "xparameters.h"
#include "xtoken_embedding.h"

extern XToken_embedding_Config XToken_embedding_ConfigTable[];

XToken_embedding_Config *XToken_embedding_LookupConfig(u16 DeviceId) {
	XToken_embedding_Config *ConfigPtr = NULL;

	int Index;

	for (Index = 0; Index < XPAR_XTOKEN_EMBEDDING_NUM_INSTANCES; Index++) {
		if (XToken_embedding_ConfigTable[Index].DeviceId == DeviceId) {
			ConfigPtr = &XToken_embedding_ConfigTable[Index];
			break;
		}
	}

	return ConfigPtr;
}

int XToken_embedding_Initialize(XToken_embedding *InstancePtr, u16 DeviceId) {
	XToken_embedding_Config *ConfigPtr;

	Xil_AssertNonvoid(InstancePtr != NULL);

	ConfigPtr = XToken_embedding_LookupConfig(DeviceId);
	if (ConfigPtr == NULL) {
		InstancePtr->IsReady = 0;
		return (XST_DEVICE_NOT_FOUND);
	}

	return XToken_embedding_CfgInitialize(InstancePtr, ConfigPtr);
}

#endif

