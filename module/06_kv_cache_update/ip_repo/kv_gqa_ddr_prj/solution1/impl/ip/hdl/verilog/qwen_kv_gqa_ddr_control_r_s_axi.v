// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
`timescale 1ns/1ps
module qwen_kv_gqa_ddr_control_r_s_axi
#(parameter
    C_S_AXI_ADDR_WIDTH = 7,
    C_S_AXI_DATA_WIDTH = 32
)(
    input  wire                          ACLK,
    input  wire                          ARESET,
    input  wire                          ACLK_EN,
    input  wire [C_S_AXI_ADDR_WIDTH-1:0] AWADDR,
    input  wire                          AWVALID,
    output wire                          AWREADY,
    input  wire [C_S_AXI_DATA_WIDTH-1:0] WDATA,
    input  wire [C_S_AXI_DATA_WIDTH/8-1:0] WSTRB,
    input  wire                          WVALID,
    output wire                          WREADY,
    output wire [1:0]                    BRESP,
    output wire                          BVALID,
    input  wire                          BREADY,
    input  wire [C_S_AXI_ADDR_WIDTH-1:0] ARADDR,
    input  wire                          ARVALID,
    output wire                          ARREADY,
    output wire [C_S_AXI_DATA_WIDTH-1:0] RDATA,
    output wire [1:0]                    RRESP,
    output wire                          RVALID,
    input  wire                          RREADY,
    output wire [63:0]                   k_input,
    output wire [63:0]                   v_input,
    output wire [63:0]                   k_cache,
    output wire [63:0]                   v_cache,
    output wire [63:0]                   k_repeated_debug,
    output wire [63:0]                   v_repeated_debug,
    output wire [63:0]                   cache_len_after_update,
    output wire [63:0]                   status
);
//------------------------Address Info-------------------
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

//------------------------Parameter----------------------
localparam
    ADDR_K_INPUT_DATA_0                = 7'h10,
    ADDR_K_INPUT_DATA_1                = 7'h14,
    ADDR_K_INPUT_CTRL                  = 7'h18,
    ADDR_V_INPUT_DATA_0                = 7'h1c,
    ADDR_V_INPUT_DATA_1                = 7'h20,
    ADDR_V_INPUT_CTRL                  = 7'h24,
    ADDR_K_CACHE_DATA_0                = 7'h28,
    ADDR_K_CACHE_DATA_1                = 7'h2c,
    ADDR_K_CACHE_CTRL                  = 7'h30,
    ADDR_V_CACHE_DATA_0                = 7'h34,
    ADDR_V_CACHE_DATA_1                = 7'h38,
    ADDR_V_CACHE_CTRL                  = 7'h3c,
    ADDR_K_REPEATED_DEBUG_DATA_0       = 7'h40,
    ADDR_K_REPEATED_DEBUG_DATA_1       = 7'h44,
    ADDR_K_REPEATED_DEBUG_CTRL         = 7'h48,
    ADDR_V_REPEATED_DEBUG_DATA_0       = 7'h4c,
    ADDR_V_REPEATED_DEBUG_DATA_1       = 7'h50,
    ADDR_V_REPEATED_DEBUG_CTRL         = 7'h54,
    ADDR_CACHE_LEN_AFTER_UPDATE_DATA_0 = 7'h58,
    ADDR_CACHE_LEN_AFTER_UPDATE_DATA_1 = 7'h5c,
    ADDR_CACHE_LEN_AFTER_UPDATE_CTRL   = 7'h60,
    ADDR_STATUS_DATA_0                 = 7'h64,
    ADDR_STATUS_DATA_1                 = 7'h68,
    ADDR_STATUS_CTRL                   = 7'h6c,
    WRIDLE                             = 2'd0,
    WRDATA                             = 2'd1,
    WRRESP                             = 2'd2,
    WRRESET                            = 2'd3,
    RDIDLE                             = 2'd0,
    RDDATA                             = 2'd1,
    RDRESET                            = 2'd2,
    ADDR_BITS                = 7;

//------------------------Local signal-------------------
    reg  [1:0]                    wstate = WRRESET;
    reg  [1:0]                    wnext;
    reg  [ADDR_BITS-1:0]          waddr;
    wire [C_S_AXI_DATA_WIDTH-1:0] wmask;
    wire                          aw_hs;
    wire                          w_hs;
    reg  [1:0]                    rstate = RDRESET;
    reg  [1:0]                    rnext;
    reg  [C_S_AXI_DATA_WIDTH-1:0] rdata;
    wire                          ar_hs;
    wire [ADDR_BITS-1:0]          raddr;
    // internal registers
    reg  [63:0]                   int_k_input = 'b0;
    reg  [63:0]                   int_v_input = 'b0;
    reg  [63:0]                   int_k_cache = 'b0;
    reg  [63:0]                   int_v_cache = 'b0;
    reg  [63:0]                   int_k_repeated_debug = 'b0;
    reg  [63:0]                   int_v_repeated_debug = 'b0;
    reg  [63:0]                   int_cache_len_after_update = 'b0;
    reg  [63:0]                   int_status = 'b0;

//------------------------Instantiation------------------


//------------------------AXI write fsm------------------
assign AWREADY = (wstate == WRIDLE);
assign WREADY  = (wstate == WRDATA);
assign BRESP   = 2'b00;  // OKAY
assign BVALID  = (wstate == WRRESP);
assign wmask   = { {8{WSTRB[3]}}, {8{WSTRB[2]}}, {8{WSTRB[1]}}, {8{WSTRB[0]}} };
assign aw_hs   = AWVALID & AWREADY;
assign w_hs    = WVALID & WREADY;

// wstate
always @(posedge ACLK) begin
    if (ARESET)
        wstate <= WRRESET;
    else if (ACLK_EN)
        wstate <= wnext;
end

// wnext
always @(*) begin
    case (wstate)
        WRIDLE:
            if (AWVALID)
                wnext = WRDATA;
            else
                wnext = WRIDLE;
        WRDATA:
            if (WVALID)
                wnext = WRRESP;
            else
                wnext = WRDATA;
        WRRESP:
            if (BREADY)
                wnext = WRIDLE;
            else
                wnext = WRRESP;
        default:
            wnext = WRIDLE;
    endcase
end

// waddr
always @(posedge ACLK) begin
    if (ACLK_EN) begin
        if (aw_hs)
            waddr <= AWADDR[ADDR_BITS-1:0];
    end
end

//------------------------AXI read fsm-------------------
assign ARREADY = (rstate == RDIDLE);
assign RDATA   = rdata;
assign RRESP   = 2'b00;  // OKAY
assign RVALID  = (rstate == RDDATA);
assign ar_hs   = ARVALID & ARREADY;
assign raddr   = ARADDR[ADDR_BITS-1:0];

// rstate
always @(posedge ACLK) begin
    if (ARESET)
        rstate <= RDRESET;
    else if (ACLK_EN)
        rstate <= rnext;
end

// rnext
always @(*) begin
    case (rstate)
        RDIDLE:
            if (ARVALID)
                rnext = RDDATA;
            else
                rnext = RDIDLE;
        RDDATA:
            if (RREADY & RVALID)
                rnext = RDIDLE;
            else
                rnext = RDDATA;
        default:
            rnext = RDIDLE;
    endcase
end

// rdata
always @(posedge ACLK) begin
    if (ACLK_EN) begin
        if (ar_hs) begin
            rdata <= 'b0;
            case (raddr)
                ADDR_K_INPUT_DATA_0: begin
                    rdata <= int_k_input[31:0];
                end
                ADDR_K_INPUT_DATA_1: begin
                    rdata <= int_k_input[63:32];
                end
                ADDR_V_INPUT_DATA_0: begin
                    rdata <= int_v_input[31:0];
                end
                ADDR_V_INPUT_DATA_1: begin
                    rdata <= int_v_input[63:32];
                end
                ADDR_K_CACHE_DATA_0: begin
                    rdata <= int_k_cache[31:0];
                end
                ADDR_K_CACHE_DATA_1: begin
                    rdata <= int_k_cache[63:32];
                end
                ADDR_V_CACHE_DATA_0: begin
                    rdata <= int_v_cache[31:0];
                end
                ADDR_V_CACHE_DATA_1: begin
                    rdata <= int_v_cache[63:32];
                end
                ADDR_K_REPEATED_DEBUG_DATA_0: begin
                    rdata <= int_k_repeated_debug[31:0];
                end
                ADDR_K_REPEATED_DEBUG_DATA_1: begin
                    rdata <= int_k_repeated_debug[63:32];
                end
                ADDR_V_REPEATED_DEBUG_DATA_0: begin
                    rdata <= int_v_repeated_debug[31:0];
                end
                ADDR_V_REPEATED_DEBUG_DATA_1: begin
                    rdata <= int_v_repeated_debug[63:32];
                end
                ADDR_CACHE_LEN_AFTER_UPDATE_DATA_0: begin
                    rdata <= int_cache_len_after_update[31:0];
                end
                ADDR_CACHE_LEN_AFTER_UPDATE_DATA_1: begin
                    rdata <= int_cache_len_after_update[63:32];
                end
                ADDR_STATUS_DATA_0: begin
                    rdata <= int_status[31:0];
                end
                ADDR_STATUS_DATA_1: begin
                    rdata <= int_status[63:32];
                end
            endcase
        end
    end
end


//------------------------Register logic-----------------
assign k_input                = int_k_input;
assign v_input                = int_v_input;
assign k_cache                = int_k_cache;
assign v_cache                = int_v_cache;
assign k_repeated_debug       = int_k_repeated_debug;
assign v_repeated_debug       = int_v_repeated_debug;
assign cache_len_after_update = int_cache_len_after_update;
assign status                 = int_status;
// int_k_input[31:0]
always @(posedge ACLK) begin
    if (ARESET)
        int_k_input[31:0] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_K_INPUT_DATA_0)
            int_k_input[31:0] <= (WDATA[31:0] & wmask) | (int_k_input[31:0] & ~wmask);
    end
end

// int_k_input[63:32]
always @(posedge ACLK) begin
    if (ARESET)
        int_k_input[63:32] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_K_INPUT_DATA_1)
            int_k_input[63:32] <= (WDATA[31:0] & wmask) | (int_k_input[63:32] & ~wmask);
    end
end

// int_v_input[31:0]
always @(posedge ACLK) begin
    if (ARESET)
        int_v_input[31:0] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_V_INPUT_DATA_0)
            int_v_input[31:0] <= (WDATA[31:0] & wmask) | (int_v_input[31:0] & ~wmask);
    end
end

// int_v_input[63:32]
always @(posedge ACLK) begin
    if (ARESET)
        int_v_input[63:32] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_V_INPUT_DATA_1)
            int_v_input[63:32] <= (WDATA[31:0] & wmask) | (int_v_input[63:32] & ~wmask);
    end
end

// int_k_cache[31:0]
always @(posedge ACLK) begin
    if (ARESET)
        int_k_cache[31:0] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_K_CACHE_DATA_0)
            int_k_cache[31:0] <= (WDATA[31:0] & wmask) | (int_k_cache[31:0] & ~wmask);
    end
end

// int_k_cache[63:32]
always @(posedge ACLK) begin
    if (ARESET)
        int_k_cache[63:32] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_K_CACHE_DATA_1)
            int_k_cache[63:32] <= (WDATA[31:0] & wmask) | (int_k_cache[63:32] & ~wmask);
    end
end

// int_v_cache[31:0]
always @(posedge ACLK) begin
    if (ARESET)
        int_v_cache[31:0] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_V_CACHE_DATA_0)
            int_v_cache[31:0] <= (WDATA[31:0] & wmask) | (int_v_cache[31:0] & ~wmask);
    end
end

// int_v_cache[63:32]
always @(posedge ACLK) begin
    if (ARESET)
        int_v_cache[63:32] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_V_CACHE_DATA_1)
            int_v_cache[63:32] <= (WDATA[31:0] & wmask) | (int_v_cache[63:32] & ~wmask);
    end
end

// int_k_repeated_debug[31:0]
always @(posedge ACLK) begin
    if (ARESET)
        int_k_repeated_debug[31:0] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_K_REPEATED_DEBUG_DATA_0)
            int_k_repeated_debug[31:0] <= (WDATA[31:0] & wmask) | (int_k_repeated_debug[31:0] & ~wmask);
    end
end

// int_k_repeated_debug[63:32]
always @(posedge ACLK) begin
    if (ARESET)
        int_k_repeated_debug[63:32] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_K_REPEATED_DEBUG_DATA_1)
            int_k_repeated_debug[63:32] <= (WDATA[31:0] & wmask) | (int_k_repeated_debug[63:32] & ~wmask);
    end
end

// int_v_repeated_debug[31:0]
always @(posedge ACLK) begin
    if (ARESET)
        int_v_repeated_debug[31:0] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_V_REPEATED_DEBUG_DATA_0)
            int_v_repeated_debug[31:0] <= (WDATA[31:0] & wmask) | (int_v_repeated_debug[31:0] & ~wmask);
    end
end

// int_v_repeated_debug[63:32]
always @(posedge ACLK) begin
    if (ARESET)
        int_v_repeated_debug[63:32] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_V_REPEATED_DEBUG_DATA_1)
            int_v_repeated_debug[63:32] <= (WDATA[31:0] & wmask) | (int_v_repeated_debug[63:32] & ~wmask);
    end
end

// int_cache_len_after_update[31:0]
always @(posedge ACLK) begin
    if (ARESET)
        int_cache_len_after_update[31:0] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_CACHE_LEN_AFTER_UPDATE_DATA_0)
            int_cache_len_after_update[31:0] <= (WDATA[31:0] & wmask) | (int_cache_len_after_update[31:0] & ~wmask);
    end
end

// int_cache_len_after_update[63:32]
always @(posedge ACLK) begin
    if (ARESET)
        int_cache_len_after_update[63:32] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_CACHE_LEN_AFTER_UPDATE_DATA_1)
            int_cache_len_after_update[63:32] <= (WDATA[31:0] & wmask) | (int_cache_len_after_update[63:32] & ~wmask);
    end
end

// int_status[31:0]
always @(posedge ACLK) begin
    if (ARESET)
        int_status[31:0] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_STATUS_DATA_0)
            int_status[31:0] <= (WDATA[31:0] & wmask) | (int_status[31:0] & ~wmask);
    end
end

// int_status[63:32]
always @(posedge ACLK) begin
    if (ARESET)
        int_status[63:32] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_STATUS_DATA_1)
            int_status[63:32] <= (WDATA[31:0] & wmask) | (int_status[63:32] & ~wmask);
    end
end


//------------------------Memory logic-------------------

endmodule
