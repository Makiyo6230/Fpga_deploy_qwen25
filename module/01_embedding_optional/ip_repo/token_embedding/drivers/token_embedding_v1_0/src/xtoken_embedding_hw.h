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
// 0x10 : Data signal of input_ids
//        bit 31~0 - input_ids[31:0] (Read/Write)
// 0x14 : Data signal of input_ids
//        bit 31~0 - input_ids[63:32] (Read/Write)
// 0x18 : reserved
// 0x1c : Data signal of embedding_table
//        bit 31~0 - embedding_table[31:0] (Read/Write)
// 0x20 : Data signal of embedding_table
//        bit 31~0 - embedding_table[63:32] (Read/Write)
// 0x24 : reserved
// 0x28 : Data signal of output_r
//        bit 31~0 - output_r[31:0] (Read/Write)
// 0x2c : Data signal of output_r
//        bit 31~0 - output_r[63:32] (Read/Write)
// 0x30 : reserved
// 0x34 : Data signal of token_count
//        bit 31~0 - token_count[31:0] (Read/Write)
// 0x38 : reserved
// 0x3c : Data signal of hidden_size
//        bit 31~0 - hidden_size[31:0] (Read/Write)
// 0x40 : reserved
// 0x44 : Data signal of vocab_size
//        bit 31~0 - vocab_size[31:0] (Read/Write)
// 0x48 : reserved
// 0x4c : Data signal of status
//        bit 31~0 - status[31:0] (Read)
// 0x50 : Control signal of status
//        bit 0  - status_ap_vld (Read/COR)
//        others - reserved
// (SC = Self Clear, COR = Clear on Read, TOW = Toggle on Write, COH = Clear on Handshake)

#define XTOKEN_EMBEDDING_CONTROL_ADDR_AP_CTRL              0x00
#define XTOKEN_EMBEDDING_CONTROL_ADDR_GIE                  0x04
#define XTOKEN_EMBEDDING_CONTROL_ADDR_IER                  0x08
#define XTOKEN_EMBEDDING_CONTROL_ADDR_ISR                  0x0c
#define XTOKEN_EMBEDDING_CONTROL_ADDR_INPUT_IDS_DATA       0x10
#define XTOKEN_EMBEDDING_CONTROL_BITS_INPUT_IDS_DATA       64
#define XTOKEN_EMBEDDING_CONTROL_ADDR_EMBEDDING_TABLE_DATA 0x1c
#define XTOKEN_EMBEDDING_CONTROL_BITS_EMBEDDING_TABLE_DATA 64
#define XTOKEN_EMBEDDING_CONTROL_ADDR_OUTPUT_R_DATA        0x28
#define XTOKEN_EMBEDDING_CONTROL_BITS_OUTPUT_R_DATA        64
#define XTOKEN_EMBEDDING_CONTROL_ADDR_TOKEN_COUNT_DATA     0x34
#define XTOKEN_EMBEDDING_CONTROL_BITS_TOKEN_COUNT_DATA     32
#define XTOKEN_EMBEDDING_CONTROL_ADDR_HIDDEN_SIZE_DATA     0x3c
#define XTOKEN_EMBEDDING_CONTROL_BITS_HIDDEN_SIZE_DATA     32
#define XTOKEN_EMBEDDING_CONTROL_ADDR_VOCAB_SIZE_DATA      0x44
#define XTOKEN_EMBEDDING_CONTROL_BITS_VOCAB_SIZE_DATA      32
#define XTOKEN_EMBEDDING_CONTROL_ADDR_STATUS_DATA          0x4c
#define XTOKEN_EMBEDDING_CONTROL_BITS_STATUS_DATA          32
#define XTOKEN_EMBEDDING_CONTROL_ADDR_STATUS_CTRL          0x50

