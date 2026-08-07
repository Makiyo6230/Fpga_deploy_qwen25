// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
// control
// 0x00 : reserved
// 0x04 : reserved
// 0x08 : reserved
// 0x0c : reserved
// 0x10 : Data signal of attn_output
//        bit 31~0 - attn_output[31:0] (Read/Write)
// 0x14 : Data signal of attn_output
//        bit 31~0 - attn_output[63:32] (Read/Write)
// 0x18 : reserved
// 0x1c : Data signal of attn_weights
//        bit 31~0 - attn_weights[31:0] (Read/Write)
// 0x20 : Data signal of attn_weights
//        bit 31~0 - attn_weights[63:32] (Read/Write)
// 0x24 : reserved
// 0x28 : Data signal of in_q
//        bit 31~0 - in_q[31:0] (Read/Write)
// 0x2c : Data signal of in_q
//        bit 31~0 - in_q[63:32] (Read/Write)
// 0x30 : reserved
// 0x34 : Data signal of in_k
//        bit 31~0 - in_k[31:0] (Read/Write)
// 0x38 : Data signal of in_k
//        bit 31~0 - in_k[63:32] (Read/Write)
// 0x3c : reserved
// 0x40 : Data signal of in_v
//        bit 31~0 - in_v[31:0] (Read/Write)
// 0x44 : Data signal of in_v
//        bit 31~0 - in_v[63:32] (Read/Write)
// 0x48 : reserved
// (SC = Self Clear, COR = Clear on Read, TOW = Toggle on Write, COH = Clear on Handshake)

#define XM8_ATTN_D64_CONTROL_ADDR_ATTN_OUTPUT_DATA  0x10
#define XM8_ATTN_D64_CONTROL_BITS_ATTN_OUTPUT_DATA  64
#define XM8_ATTN_D64_CONTROL_ADDR_ATTN_WEIGHTS_DATA 0x1c
#define XM8_ATTN_D64_CONTROL_BITS_ATTN_WEIGHTS_DATA 64
#define XM8_ATTN_D64_CONTROL_ADDR_IN_Q_DATA         0x28
#define XM8_ATTN_D64_CONTROL_BITS_IN_Q_DATA         64
#define XM8_ATTN_D64_CONTROL_ADDR_IN_K_DATA         0x34
#define XM8_ATTN_D64_CONTROL_BITS_IN_K_DATA         64
#define XM8_ATTN_D64_CONTROL_ADDR_IN_V_DATA         0x40
#define XM8_ATTN_D64_CONTROL_BITS_IN_V_DATA         64

