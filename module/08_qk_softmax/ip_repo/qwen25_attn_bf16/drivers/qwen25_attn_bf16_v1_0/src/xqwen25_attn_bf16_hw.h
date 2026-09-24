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
// 0x10 : Data signal of in_q
//        bit 31~0 - in_q[31:0] (Read/Write)
// 0x14 : Data signal of in_q
//        bit 31~0 - in_q[63:32] (Read/Write)
// 0x18 : reserved
// 0x1c : Data signal of in_k
//        bit 31~0 - in_k[31:0] (Read/Write)
// 0x20 : Data signal of in_k
//        bit 31~0 - in_k[63:32] (Read/Write)
// 0x24 : reserved
// 0x28 : Data signal of in_v
//        bit 31~0 - in_v[31:0] (Read/Write)
// 0x2c : Data signal of in_v
//        bit 31~0 - in_v[63:32] (Read/Write)
// 0x30 : reserved
// 0x34 : Data signal of attn_output
//        bit 31~0 - attn_output[31:0] (Read/Write)
// 0x38 : Data signal of attn_output
//        bit 31~0 - attn_output[63:32] (Read/Write)
// 0x3c : reserved
// 0x40 : Data signal of attn_weights
//        bit 31~0 - attn_weights[31:0] (Read/Write)
// 0x44 : Data signal of attn_weights
//        bit 31~0 - attn_weights[63:32] (Read/Write)
// 0x48 : reserved
// 0x4c : Data signal of B
//        bit 31~0 - B[31:0] (Read/Write)
// 0x50 : reserved
// 0x54 : Data signal of T
//        bit 31~0 - T[31:0] (Read/Write)
// 0x58 : reserved
// 0x5c : Data signal of CL
//        bit 31~0 - CL[31:0] (Read/Write)
// 0x60 : reserved
// 0x64 : Data signal of causal
//        bit 31~0 - causal[31:0] (Read/Write)
// 0x68 : reserved
// 0x6c : Data signal of pl_k_cache
//        bit 31~0 - pl_k_cache[31:0] (Read/Write)
// 0x70 : Data signal of pl_k_cache
//        bit 31~0 - pl_k_cache[63:32] (Read/Write)
// 0x74 : reserved
// 0x78 : Data signal of pl_v_cache
//        bit 31~0 - pl_v_cache[31:0] (Read/Write)
// 0x7c : Data signal of pl_v_cache
//        bit 31~0 - pl_v_cache[63:32] (Read/Write)
// 0x80 : reserved
// 0x84 : Data signal of layer_id
//        bit 31~0 - layer_id[31:0] (Read/Write)
// 0x88 : reserved
// 0x8c : Data signal of cache_stride
//        bit 31~0 - cache_stride[31:0] (Read/Write)
// 0x90 : reserved
// 0x94 : Data signal of use_pl_kv
//        bit 31~0 - use_pl_kv[31:0] (Read/Write)
// 0x98 : reserved
// (SC = Self Clear, COR = Clear on Read, TOW = Toggle on Write, COH = Clear on Handshake)

#define XQWEN25_ATTN_BF16_CONTROL_ADDR_AP_CTRL           0x00
#define XQWEN25_ATTN_BF16_CONTROL_ADDR_GIE               0x04
#define XQWEN25_ATTN_BF16_CONTROL_ADDR_IER               0x08
#define XQWEN25_ATTN_BF16_CONTROL_ADDR_ISR               0x0c
#define XQWEN25_ATTN_BF16_CONTROL_ADDR_IN_Q_DATA         0x10
#define XQWEN25_ATTN_BF16_CONTROL_BITS_IN_Q_DATA         64
#define XQWEN25_ATTN_BF16_CONTROL_ADDR_IN_K_DATA         0x1c
#define XQWEN25_ATTN_BF16_CONTROL_BITS_IN_K_DATA         64
#define XQWEN25_ATTN_BF16_CONTROL_ADDR_IN_V_DATA         0x28
#define XQWEN25_ATTN_BF16_CONTROL_BITS_IN_V_DATA         64
#define XQWEN25_ATTN_BF16_CONTROL_ADDR_ATTN_OUTPUT_DATA  0x34
#define XQWEN25_ATTN_BF16_CONTROL_BITS_ATTN_OUTPUT_DATA  64
#define XQWEN25_ATTN_BF16_CONTROL_ADDR_ATTN_WEIGHTS_DATA 0x40
#define XQWEN25_ATTN_BF16_CONTROL_BITS_ATTN_WEIGHTS_DATA 64
#define XQWEN25_ATTN_BF16_CONTROL_ADDR_B_DATA            0x4c
#define XQWEN25_ATTN_BF16_CONTROL_BITS_B_DATA            32
#define XQWEN25_ATTN_BF16_CONTROL_ADDR_T_DATA            0x54
#define XQWEN25_ATTN_BF16_CONTROL_BITS_T_DATA            32
#define XQWEN25_ATTN_BF16_CONTROL_ADDR_CL_DATA           0x5c
#define XQWEN25_ATTN_BF16_CONTROL_BITS_CL_DATA           32
#define XQWEN25_ATTN_BF16_CONTROL_ADDR_CAUSAL_DATA       0x64
#define XQWEN25_ATTN_BF16_CONTROL_BITS_CAUSAL_DATA       32
#define XQWEN25_ATTN_BF16_CONTROL_ADDR_PL_K_CACHE_DATA   0x6c
#define XQWEN25_ATTN_BF16_CONTROL_BITS_PL_K_CACHE_DATA   64
#define XQWEN25_ATTN_BF16_CONTROL_ADDR_PL_V_CACHE_DATA   0x78
#define XQWEN25_ATTN_BF16_CONTROL_BITS_PL_V_CACHE_DATA   64
#define XQWEN25_ATTN_BF16_CONTROL_ADDR_LAYER_ID_DATA     0x84
#define XQWEN25_ATTN_BF16_CONTROL_BITS_LAYER_ID_DATA     32
#define XQWEN25_ATTN_BF16_CONTROL_ADDR_CACHE_STRIDE_DATA 0x8c
#define XQWEN25_ATTN_BF16_CONTROL_BITS_CACHE_STRIDE_DATA 32
#define XQWEN25_ATTN_BF16_CONTROL_ADDR_USE_PL_KV_DATA    0x94
#define XQWEN25_ATTN_BF16_CONTROL_BITS_USE_PL_KV_DATA    32

