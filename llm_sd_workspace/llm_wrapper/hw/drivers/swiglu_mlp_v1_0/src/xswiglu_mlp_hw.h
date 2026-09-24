// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
// control
// 0x00 : Control signals
//        bit 0  - ap_start (Read/Write/COH)
//        bit 1  - ap_done (Read/COR)
//        bit 2  - ap_idle (Read)
//        bit 3  - ap_ready (Read/COR)
//        bit 7  - auto_restart (Read/Write)
//        others - reserved
// 0x04 : Global Interrupt Enable Register
//        bit 0  - Global Interrupt Enable (Read/Write)
//        others - reserved
// 0x08 : IP Interrupt Enable Register (Read/Write)
//        bit 0  - enable ap_done interrupt (Read/Write)
//        bit 1  - enable ap_ready interrupt (Read/Write)
//        others - reserved
// 0x0c : IP Interrupt Status Register (Read/TOW)
//        bit 0  - ap_done (COR/TOW)
//        bit 1  - ap_ready (COR/TOW)
//        others - reserved
// 0x10 : Data signal of x
//        bit 31~0 - x[31:0] (Read/Write)
// 0x14 : Data signal of x
//        bit 31~0 - x[63:32] (Read/Write)
// 0x18 : reserved
// 0x1c : Data signal of w_gate
//        bit 31~0 - w_gate[31:0] (Read/Write)
// 0x20 : Data signal of w_gate
//        bit 31~0 - w_gate[63:32] (Read/Write)
// 0x24 : reserved
// 0x28 : Data signal of w_up
//        bit 31~0 - w_up[31:0] (Read/Write)
// 0x2c : Data signal of w_up
//        bit 31~0 - w_up[63:32] (Read/Write)
// 0x30 : reserved
// 0x34 : Data signal of w_down
//        bit 31~0 - w_down[31:0] (Read/Write)
// 0x38 : Data signal of w_down
//        bit 31~0 - w_down[63:32] (Read/Write)
// 0x3c : reserved
// 0x40 : Data signal of out_r
//        bit 31~0 - out_r[31:0] (Read/Write)
// 0x44 : Data signal of out_r
//        bit 31~0 - out_r[63:32] (Read/Write)
// 0x48 : reserved
// (SC = Self Clear, COR = Clear on Read, TOW = Toggle on Write, COH = Clear on Handshake)

#define XSWIGLU_MLP_CONTROL_ADDR_AP_CTRL     0x00
#define XSWIGLU_MLP_CONTROL_ADDR_GIE         0x04
#define XSWIGLU_MLP_CONTROL_ADDR_IER         0x08
#define XSWIGLU_MLP_CONTROL_ADDR_ISR         0x0c
#define XSWIGLU_MLP_CONTROL_ADDR_X_DATA      0x10
#define XSWIGLU_MLP_CONTROL_BITS_X_DATA      64
#define XSWIGLU_MLP_CONTROL_ADDR_W_GATE_DATA 0x1c
#define XSWIGLU_MLP_CONTROL_BITS_W_GATE_DATA 64
#define XSWIGLU_MLP_CONTROL_ADDR_W_UP_DATA   0x28
#define XSWIGLU_MLP_CONTROL_BITS_W_UP_DATA   64
#define XSWIGLU_MLP_CONTROL_ADDR_W_DOWN_DATA 0x34
#define XSWIGLU_MLP_CONTROL_BITS_W_DOWN_DATA 64
#define XSWIGLU_MLP_CONTROL_ADDR_OUT_R_DATA  0x40
#define XSWIGLU_MLP_CONTROL_BITS_OUT_R_DATA  64

