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
// 0x10 : Data signal of layer_id
//        bit 31~0 - layer_id[31:0] (Read/Write)
// 0x14 : reserved
// 0x18 : Data signal of start_pos
//        bit 31~0 - start_pos[31:0] (Read/Write)
// 0x1c : reserved
// 0x20 : Data signal of token_count
//        bit 31~0 - token_count[31:0] (Read/Write)
// 0x24 : reserved
// 0x28 : Data signal of emit_repeated
//        bit 31~0 - emit_repeated[31:0] (Read/Write)
// 0x2c : reserved
// (SC = Self Clear, COR = Clear on Read, TOW = Toggle on Write, COH = Clear on Handshake)

#define XQWEN_KV_GQA_DDR_CONTROL_ADDR_AP_CTRL            0x00
#define XQWEN_KV_GQA_DDR_CONTROL_ADDR_GIE                0x04
#define XQWEN_KV_GQA_DDR_CONTROL_ADDR_IER                0x08
#define XQWEN_KV_GQA_DDR_CONTROL_ADDR_ISR                0x0c
#define XQWEN_KV_GQA_DDR_CONTROL_ADDR_LAYER_ID_DATA      0x10
#define XQWEN_KV_GQA_DDR_CONTROL_BITS_LAYER_ID_DATA      32
#define XQWEN_KV_GQA_DDR_CONTROL_ADDR_START_POS_DATA     0x18
#define XQWEN_KV_GQA_DDR_CONTROL_BITS_START_POS_DATA     32
#define XQWEN_KV_GQA_DDR_CONTROL_ADDR_TOKEN_COUNT_DATA   0x20
#define XQWEN_KV_GQA_DDR_CONTROL_BITS_TOKEN_COUNT_DATA   32
#define XQWEN_KV_GQA_DDR_CONTROL_ADDR_EMIT_REPEATED_DATA 0x28
#define XQWEN_KV_GQA_DDR_CONTROL_BITS_EMIT_REPEATED_DATA 32

// control_r
// 0x00 : reserved
// 0x04 : reserved
// 0x08 : reserved
// 0x0c : reserved
// 0x10 : Data signal of k_input
//        bit 31~0 - k_input[31:0] (Read/Write)
// 0x14 : Data signal of k_input
//        bit 31~0 - k_input[63:32] (Read/Write)
// 0x18 : reserved
// 0x1c : Data signal of v_input
//        bit 31~0 - v_input[31:0] (Read/Write)
// 0x20 : Data signal of v_input
//        bit 31~0 - v_input[63:32] (Read/Write)
// 0x24 : reserved
// 0x28 : Data signal of k_cache
//        bit 31~0 - k_cache[31:0] (Read/Write)
// 0x2c : Data signal of k_cache
//        bit 31~0 - k_cache[63:32] (Read/Write)
// 0x30 : reserved
// 0x34 : Data signal of v_cache
//        bit 31~0 - v_cache[31:0] (Read/Write)
// 0x38 : Data signal of v_cache
//        bit 31~0 - v_cache[63:32] (Read/Write)
// 0x3c : reserved
// 0x40 : Data signal of k_repeated_debug
//        bit 31~0 - k_repeated_debug[31:0] (Read/Write)
// 0x44 : Data signal of k_repeated_debug
//        bit 31~0 - k_repeated_debug[63:32] (Read/Write)
// 0x48 : reserved
// 0x4c : Data signal of v_repeated_debug
//        bit 31~0 - v_repeated_debug[31:0] (Read/Write)
// 0x50 : Data signal of v_repeated_debug
//        bit 31~0 - v_repeated_debug[63:32] (Read/Write)
// 0x54 : reserved
// 0x58 : Data signal of cache_len_after_update
//        bit 31~0 - cache_len_after_update[31:0] (Read/Write)
// 0x5c : Data signal of cache_len_after_update
//        bit 31~0 - cache_len_after_update[63:32] (Read/Write)
// 0x60 : reserved
// 0x64 : Data signal of status
//        bit 31~0 - status[31:0] (Read/Write)
// 0x68 : Data signal of status
//        bit 31~0 - status[63:32] (Read/Write)
// 0x6c : reserved
// (SC = Self Clear, COR = Clear on Read, TOW = Toggle on Write, COH = Clear on Handshake)

#define XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_K_INPUT_DATA                0x10
#define XQWEN_KV_GQA_DDR_CONTROL_R_BITS_K_INPUT_DATA                64
#define XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_V_INPUT_DATA                0x1c
#define XQWEN_KV_GQA_DDR_CONTROL_R_BITS_V_INPUT_DATA                64
#define XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_K_CACHE_DATA                0x28
#define XQWEN_KV_GQA_DDR_CONTROL_R_BITS_K_CACHE_DATA                64
#define XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_V_CACHE_DATA                0x34
#define XQWEN_KV_GQA_DDR_CONTROL_R_BITS_V_CACHE_DATA                64
#define XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_K_REPEATED_DEBUG_DATA       0x40
#define XQWEN_KV_GQA_DDR_CONTROL_R_BITS_K_REPEATED_DEBUG_DATA       64
#define XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_V_REPEATED_DEBUG_DATA       0x4c
#define XQWEN_KV_GQA_DDR_CONTROL_R_BITS_V_REPEATED_DEBUG_DATA       64
#define XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_CACHE_LEN_AFTER_UPDATE_DATA 0x58
#define XQWEN_KV_GQA_DDR_CONTROL_R_BITS_CACHE_LEN_AFTER_UPDATE_DATA 64
#define XQWEN_KV_GQA_DDR_CONTROL_R_ADDR_STATUS_DATA                 0x64
#define XQWEN_KV_GQA_DDR_CONTROL_R_BITS_STATUS_DATA                 64

