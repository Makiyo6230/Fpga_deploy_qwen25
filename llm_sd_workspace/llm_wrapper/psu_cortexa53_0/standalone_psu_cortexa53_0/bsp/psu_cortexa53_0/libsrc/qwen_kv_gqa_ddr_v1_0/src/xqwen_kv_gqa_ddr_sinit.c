// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
#ifndef __linux__

#include "xstatus.h"
#include "xparameters.h"
#include "xqwen_kv_gqa_ddr.h"

extern XQwen_kv_gqa_ddr_Config XQwen_kv_gqa_ddr_ConfigTable[];

XQwen_kv_gqa_ddr_Config *XQwen_kv_gqa_ddr_LookupConfig(u16 DeviceId) {
	XQwen_kv_gqa_ddr_Config *ConfigPtr = NULL;

	int Index;

	for (Index = 0; Index < XPAR_XQWEN_KV_GQA_DDR_NUM_INSTANCES; Index++) {
		if (XQwen_kv_gqa_ddr_ConfigTable[Index].DeviceId == DeviceId) {
			ConfigPtr = &XQwen_kv_gqa_ddr_ConfigTable[Index];
			break;
		}
	}

	return ConfigPtr;
}

int XQwen_kv_gqa_ddr_Initialize(XQwen_kv_gqa_ddr *InstancePtr, u16 DeviceId) {
	XQwen_kv_gqa_ddr_Config *ConfigPtr;

	Xil_AssertNonvoid(InstancePtr != NULL);

	ConfigPtr = XQwen_kv_gqa_ddr_LookupConfig(DeviceId);
	if (ConfigPtr == NULL) {
		InstancePtr->IsReady = 0;
		return (XST_DEVICE_NOT_FOUND);
	}

	return XQwen_kv_gqa_ddr_CfgInitialize(InstancePtr, ConfigPtr);
}

#endif

