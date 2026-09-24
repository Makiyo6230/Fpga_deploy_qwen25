// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
#ifndef __linux__

#include "xstatus.h"
#include "xparameters.h"
#include "xrmsnorm_layer0_prefill.h"

extern XRmsnorm_layer0_prefill_Config XRmsnorm_layer0_prefill_ConfigTable[];

XRmsnorm_layer0_prefill_Config *XRmsnorm_layer0_prefill_LookupConfig(u16 DeviceId) {
	XRmsnorm_layer0_prefill_Config *ConfigPtr = NULL;

	int Index;

	for (Index = 0; Index < XPAR_XRMSNORM_LAYER0_PREFILL_NUM_INSTANCES; Index++) {
		if (XRmsnorm_layer0_prefill_ConfigTable[Index].DeviceId == DeviceId) {
			ConfigPtr = &XRmsnorm_layer0_prefill_ConfigTable[Index];
			break;
		}
	}

	return ConfigPtr;
}

int XRmsnorm_layer0_prefill_Initialize(XRmsnorm_layer0_prefill *InstancePtr, u16 DeviceId) {
	XRmsnorm_layer0_prefill_Config *ConfigPtr;

	Xil_AssertNonvoid(InstancePtr != NULL);

	ConfigPtr = XRmsnorm_layer0_prefill_LookupConfig(DeviceId);
	if (ConfigPtr == NULL) {
		InstancePtr->IsReady = 0;
		return (XST_DEVICE_NOT_FOUND);
	}

	return XRmsnorm_layer0_prefill_CfgInitialize(InstancePtr, ConfigPtr);
}

#endif

