// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
// control
// 0x00 : reserved
// 0x04 : reserved
// 0x08 : reserved
// 0x0c : reserved
// 0x10 : Data signal of q_states
//        bit 31~0 - q_states[31:0] (Read/Write)
// 0x14 : Data signal of q_states
//        bit 31~0 - q_states[63:32] (Read/Write)
// 0x18 : reserved
// 0x1c : Data signal of k_states
//        bit 31~0 - k_states[31:0] (Read/Write)
// 0x20 : Data signal of k_states
//        bit 31~0 - k_states[63:32] (Read/Write)
// 0x24 : reserved
// 0x28 : Data signal of q_proj
//        bit 31~0 - q_proj[31:0] (Read/Write)
// 0x2c : Data signal of q_proj
//        bit 31~0 - q_proj[63:32] (Read/Write)
// 0x30 : reserved
// 0x34 : Data signal of k_proj
//        bit 31~0 - k_proj[31:0] (Read/Write)
// 0x38 : Data signal of k_proj
//        bit 31~0 - k_proj[63:32] (Read/Write)
// 0x3c : reserved
// 0x40 : Data signal of rope_cos
//        bit 31~0 - rope_cos[31:0] (Read/Write)
// 0x44 : Data signal of rope_cos
//        bit 31~0 - rope_cos[63:32] (Read/Write)
// 0x48 : reserved
// 0x4c : Data signal of rope_sin
//        bit 31~0 - rope_sin[31:0] (Read/Write)
// 0x50 : Data signal of rope_sin
//        bit 31~0 - rope_sin[63:32] (Read/Write)
// 0x54 : reserved
// (SC = Self Clear, COR = Clear on Read, TOW = Toggle on Write, COH = Clear on Handshake)

#define XM5_ROPE_D64_CONTROL_ADDR_Q_STATES_DATA 0x10
#define XM5_ROPE_D64_CONTROL_BITS_Q_STATES_DATA 64
#define XM5_ROPE_D64_CONTROL_ADDR_K_STATES_DATA 0x1c
#define XM5_ROPE_D64_CONTROL_BITS_K_STATES_DATA 64
#define XM5_ROPE_D64_CONTROL_ADDR_Q_PROJ_DATA   0x28
#define XM5_ROPE_D64_CONTROL_BITS_Q_PROJ_DATA   64
#define XM5_ROPE_D64_CONTROL_ADDR_K_PROJ_DATA   0x34
#define XM5_ROPE_D64_CONTROL_BITS_K_PROJ_DATA   64
#define XM5_ROPE_D64_CONTROL_ADDR_ROPE_COS_DATA 0x40
#define XM5_ROPE_D64_CONTROL_BITS_ROPE_COS_DATA 64
#define XM5_ROPE_D64_CONTROL_ADDR_ROPE_SIN_DATA 0x4c
#define XM5_ROPE_D64_CONTROL_BITS_ROPE_SIN_DATA 64

