// ==============================================================
// Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
// Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
// ==============================================================
`timescale 1ns/1ps
module qwen25_attn_bf16_control_s_axi
#(parameter
    C_S_AXI_ADDR_WIDTH = 8,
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
    output wire                          interrupt,
    output wire [63:0]                   in_q,
    output wire [63:0]                   in_k,
    output wire [63:0]                   in_v,
    output wire [63:0]                   attn_output,
    output wire [63:0]                   attn_weights,
    output wire [31:0]                   B,
    output wire [31:0]                   T,
    output wire [31:0]                   CL,
    output wire [31:0]                   causal,
    output wire [63:0]                   pl_k_cache,
    output wire [63:0]                   pl_v_cache,
    output wire [31:0]                   layer_id,
    output wire [31:0]                   cache_stride,
    output wire [31:0]                   use_pl_kv,
    output wire                          ap_start,
    input  wire                          ap_done,
    input  wire                          ap_ready,
    input  wire                          ap_idle
);
//------------------------Address Info-------------------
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

//------------------------Parameter----------------------
localparam
    ADDR_AP_CTRL             = 8'h00,
    ADDR_GIE                 = 8'h04,
    ADDR_IER                 = 8'h08,
    ADDR_ISR                 = 8'h0c,
    ADDR_IN_Q_DATA_0         = 8'h10,
    ADDR_IN_Q_DATA_1         = 8'h14,
    ADDR_IN_Q_CTRL           = 8'h18,
    ADDR_IN_K_DATA_0         = 8'h1c,
    ADDR_IN_K_DATA_1         = 8'h20,
    ADDR_IN_K_CTRL           = 8'h24,
    ADDR_IN_V_DATA_0         = 8'h28,
    ADDR_IN_V_DATA_1         = 8'h2c,
    ADDR_IN_V_CTRL           = 8'h30,
    ADDR_ATTN_OUTPUT_DATA_0  = 8'h34,
    ADDR_ATTN_OUTPUT_DATA_1  = 8'h38,
    ADDR_ATTN_OUTPUT_CTRL    = 8'h3c,
    ADDR_ATTN_WEIGHTS_DATA_0 = 8'h40,
    ADDR_ATTN_WEIGHTS_DATA_1 = 8'h44,
    ADDR_ATTN_WEIGHTS_CTRL   = 8'h48,
    ADDR_B_DATA_0            = 8'h4c,
    ADDR_B_CTRL              = 8'h50,
    ADDR_T_DATA_0            = 8'h54,
    ADDR_T_CTRL              = 8'h58,
    ADDR_CL_DATA_0           = 8'h5c,
    ADDR_CL_CTRL             = 8'h60,
    ADDR_CAUSAL_DATA_0       = 8'h64,
    ADDR_CAUSAL_CTRL         = 8'h68,
    ADDR_PL_K_CACHE_DATA_0   = 8'h6c,
    ADDR_PL_K_CACHE_DATA_1   = 8'h70,
    ADDR_PL_K_CACHE_CTRL     = 8'h74,
    ADDR_PL_V_CACHE_DATA_0   = 8'h78,
    ADDR_PL_V_CACHE_DATA_1   = 8'h7c,
    ADDR_PL_V_CACHE_CTRL     = 8'h80,
    ADDR_LAYER_ID_DATA_0     = 8'h84,
    ADDR_LAYER_ID_CTRL       = 8'h88,
    ADDR_CACHE_STRIDE_DATA_0 = 8'h8c,
    ADDR_CACHE_STRIDE_CTRL   = 8'h90,
    ADDR_USE_PL_KV_DATA_0    = 8'h94,
    ADDR_USE_PL_KV_CTRL      = 8'h98,
    WRIDLE                   = 2'd0,
    WRDATA                   = 2'd1,
    WRRESP                   = 2'd2,
    WRRESET                  = 2'd3,
    RDIDLE                   = 2'd0,
    RDDATA                   = 2'd1,
    RDRESET                  = 2'd2,
    ADDR_BITS                = 8;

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
    reg                           int_ap_idle;
    reg                           int_ap_ready = 1'b0;
    wire                          task_ap_ready;
    reg                           int_ap_done = 1'b0;
    wire                          task_ap_done;
    reg                           int_task_ap_done = 1'b0;
    reg                           int_ap_start = 1'b0;
    reg                           int_auto_restart = 1'b0;
    reg                           auto_restart_status = 1'b0;
    wire                          auto_restart_done;
    reg                           int_gie = 1'b0;
    reg  [1:0]                    int_ier = 2'b0;
    reg  [1:0]                    int_isr = 2'b0;
    reg  [63:0]                   int_in_q = 'b0;
    reg  [63:0]                   int_in_k = 'b0;
    reg  [63:0]                   int_in_v = 'b0;
    reg  [63:0]                   int_attn_output = 'b0;
    reg  [63:0]                   int_attn_weights = 'b0;
    reg  [31:0]                   int_B = 'b0;
    reg  [31:0]                   int_T = 'b0;
    reg  [31:0]                   int_CL = 'b0;
    reg  [31:0]                   int_causal = 'b0;
    reg  [63:0]                   int_pl_k_cache = 'b0;
    reg  [63:0]                   int_pl_v_cache = 'b0;
    reg  [31:0]                   int_layer_id = 'b0;
    reg  [31:0]                   int_cache_stride = 'b0;
    reg  [31:0]                   int_use_pl_kv = 'b0;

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
                ADDR_AP_CTRL: begin
                    rdata[0] <= int_ap_start;
                    rdata[1] <= int_task_ap_done;
                    rdata[2] <= int_ap_idle;
                    rdata[3] <= int_ap_ready;
                    rdata[7] <= int_auto_restart;
                end
                ADDR_GIE: begin
                    rdata <= int_gie;
                end
                ADDR_IER: begin
                    rdata <= int_ier;
                end
                ADDR_ISR: begin
                    rdata <= int_isr;
                end
                ADDR_IN_Q_DATA_0: begin
                    rdata <= int_in_q[31:0];
                end
                ADDR_IN_Q_DATA_1: begin
                    rdata <= int_in_q[63:32];
                end
                ADDR_IN_K_DATA_0: begin
                    rdata <= int_in_k[31:0];
                end
                ADDR_IN_K_DATA_1: begin
                    rdata <= int_in_k[63:32];
                end
                ADDR_IN_V_DATA_0: begin
                    rdata <= int_in_v[31:0];
                end
                ADDR_IN_V_DATA_1: begin
                    rdata <= int_in_v[63:32];
                end
                ADDR_ATTN_OUTPUT_DATA_0: begin
                    rdata <= int_attn_output[31:0];
                end
                ADDR_ATTN_OUTPUT_DATA_1: begin
                    rdata <= int_attn_output[63:32];
                end
                ADDR_ATTN_WEIGHTS_DATA_0: begin
                    rdata <= int_attn_weights[31:0];
                end
                ADDR_ATTN_WEIGHTS_DATA_1: begin
                    rdata <= int_attn_weights[63:32];
                end
                ADDR_B_DATA_0: begin
                    rdata <= int_B[31:0];
                end
                ADDR_T_DATA_0: begin
                    rdata <= int_T[31:0];
                end
                ADDR_CL_DATA_0: begin
                    rdata <= int_CL[31:0];
                end
                ADDR_CAUSAL_DATA_0: begin
                    rdata <= int_causal[31:0];
                end
                ADDR_PL_K_CACHE_DATA_0: begin
                    rdata <= int_pl_k_cache[31:0];
                end
                ADDR_PL_K_CACHE_DATA_1: begin
                    rdata <= int_pl_k_cache[63:32];
                end
                ADDR_PL_V_CACHE_DATA_0: begin
                    rdata <= int_pl_v_cache[31:0];
                end
                ADDR_PL_V_CACHE_DATA_1: begin
                    rdata <= int_pl_v_cache[63:32];
                end
                ADDR_LAYER_ID_DATA_0: begin
                    rdata <= int_layer_id[31:0];
                end
                ADDR_CACHE_STRIDE_DATA_0: begin
                    rdata <= int_cache_stride[31:0];
                end
                ADDR_USE_PL_KV_DATA_0: begin
                    rdata <= int_use_pl_kv[31:0];
                end
            endcase
        end
    end
end


//------------------------Register logic-----------------
assign interrupt         = int_gie & (|int_isr);
assign ap_start          = int_ap_start;
assign task_ap_done      = (ap_done && !auto_restart_status) || auto_restart_done;
assign task_ap_ready     = ap_ready && !int_auto_restart;
assign auto_restart_done = auto_restart_status && (ap_idle && !int_ap_idle);
assign in_q              = int_in_q;
assign in_k              = int_in_k;
assign in_v              = int_in_v;
assign attn_output       = int_attn_output;
assign attn_weights      = int_attn_weights;
assign B                 = int_B;
assign T                 = int_T;
assign CL                = int_CL;
assign causal            = int_causal;
assign pl_k_cache        = int_pl_k_cache;
assign pl_v_cache        = int_pl_v_cache;
assign layer_id          = int_layer_id;
assign cache_stride      = int_cache_stride;
assign use_pl_kv         = int_use_pl_kv;
// int_ap_start
always @(posedge ACLK) begin
    if (ARESET)
        int_ap_start <= 1'b0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_AP_CTRL && WSTRB[0] && WDATA[0])
            int_ap_start <= 1'b1;
        else if (ap_ready)
            int_ap_start <= int_auto_restart; // clear on handshake/auto restart
    end
end

// int_ap_done
always @(posedge ACLK) begin
    if (ARESET)
        int_ap_done <= 1'b0;
    else if (ACLK_EN) begin
            int_ap_done <= ap_done;
    end
end

// int_task_ap_done
always @(posedge ACLK) begin
    if (ARESET)
        int_task_ap_done <= 1'b0;
    else if (ACLK_EN) begin
        if (task_ap_done)
            int_task_ap_done <= 1'b1;
        else if (ar_hs && raddr == ADDR_AP_CTRL)
            int_task_ap_done <= 1'b0; // clear on read
    end
end

// int_ap_idle
always @(posedge ACLK) begin
    if (ARESET)
        int_ap_idle <= 1'b0;
    else if (ACLK_EN) begin
            int_ap_idle <= ap_idle;
    end
end

// int_ap_ready
always @(posedge ACLK) begin
    if (ARESET)
        int_ap_ready <= 1'b0;
    else if (ACLK_EN) begin
        if (task_ap_ready)
            int_ap_ready <= 1'b1;
        else if (ar_hs && raddr == ADDR_AP_CTRL)
            int_ap_ready <= 1'b0;
    end
end

// int_auto_restart
always @(posedge ACLK) begin
    if (ARESET)
        int_auto_restart <= 1'b0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_AP_CTRL && WSTRB[0])
            int_auto_restart <=  WDATA[7];
    end
end

// auto_restart_status
always @(posedge ACLK) begin
    if (ARESET)
        auto_restart_status <= 1'b0;
    else if (ACLK_EN) begin
        if (int_auto_restart)
            auto_restart_status <= 1'b1;
        else if (ap_idle)
            auto_restart_status <= 1'b0;
    end
end

// int_gie
always @(posedge ACLK) begin
    if (ARESET)
        int_gie <= 1'b0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_GIE && WSTRB[0])
            int_gie <= WDATA[0];
    end
end

// int_ier
always @(posedge ACLK) begin
    if (ARESET)
        int_ier <= 1'b0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_IER && WSTRB[0])
            int_ier <= WDATA[1:0];
    end
end

// int_isr[0]
always @(posedge ACLK) begin
    if (ARESET)
        int_isr[0] <= 1'b0;
    else if (ACLK_EN) begin
        if (int_ier[0] & ap_done)
            int_isr[0] <= 1'b1;
        else if (w_hs && waddr == ADDR_ISR && WSTRB[0])
            int_isr[0] <= int_isr[0] ^ WDATA[0]; // toggle on write
    end
end

// int_isr[1]
always @(posedge ACLK) begin
    if (ARESET)
        int_isr[1] <= 1'b0;
    else if (ACLK_EN) begin
        if (int_ier[1] & ap_ready)
            int_isr[1] <= 1'b1;
        else if (w_hs && waddr == ADDR_ISR && WSTRB[0])
            int_isr[1] <= int_isr[1] ^ WDATA[1]; // toggle on write
    end
end

// int_in_q[31:0]
always @(posedge ACLK) begin
    if (ARESET)
        int_in_q[31:0] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_IN_Q_DATA_0)
            int_in_q[31:0] <= (WDATA[31:0] & wmask) | (int_in_q[31:0] & ~wmask);
    end
end

// int_in_q[63:32]
always @(posedge ACLK) begin
    if (ARESET)
        int_in_q[63:32] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_IN_Q_DATA_1)
            int_in_q[63:32] <= (WDATA[31:0] & wmask) | (int_in_q[63:32] & ~wmask);
    end
end

// int_in_k[31:0]
always @(posedge ACLK) begin
    if (ARESET)
        int_in_k[31:0] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_IN_K_DATA_0)
            int_in_k[31:0] <= (WDATA[31:0] & wmask) | (int_in_k[31:0] & ~wmask);
    end
end

// int_in_k[63:32]
always @(posedge ACLK) begin
    if (ARESET)
        int_in_k[63:32] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_IN_K_DATA_1)
            int_in_k[63:32] <= (WDATA[31:0] & wmask) | (int_in_k[63:32] & ~wmask);
    end
end

// int_in_v[31:0]
always @(posedge ACLK) begin
    if (ARESET)
        int_in_v[31:0] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_IN_V_DATA_0)
            int_in_v[31:0] <= (WDATA[31:0] & wmask) | (int_in_v[31:0] & ~wmask);
    end
end

// int_in_v[63:32]
always @(posedge ACLK) begin
    if (ARESET)
        int_in_v[63:32] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_IN_V_DATA_1)
            int_in_v[63:32] <= (WDATA[31:0] & wmask) | (int_in_v[63:32] & ~wmask);
    end
end

// int_attn_output[31:0]
always @(posedge ACLK) begin
    if (ARESET)
        int_attn_output[31:0] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_ATTN_OUTPUT_DATA_0)
            int_attn_output[31:0] <= (WDATA[31:0] & wmask) | (int_attn_output[31:0] & ~wmask);
    end
end

// int_attn_output[63:32]
always @(posedge ACLK) begin
    if (ARESET)
        int_attn_output[63:32] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_ATTN_OUTPUT_DATA_1)
            int_attn_output[63:32] <= (WDATA[31:0] & wmask) | (int_attn_output[63:32] & ~wmask);
    end
end

// int_attn_weights[31:0]
always @(posedge ACLK) begin
    if (ARESET)
        int_attn_weights[31:0] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_ATTN_WEIGHTS_DATA_0)
            int_attn_weights[31:0] <= (WDATA[31:0] & wmask) | (int_attn_weights[31:0] & ~wmask);
    end
end

// int_attn_weights[63:32]
always @(posedge ACLK) begin
    if (ARESET)
        int_attn_weights[63:32] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_ATTN_WEIGHTS_DATA_1)
            int_attn_weights[63:32] <= (WDATA[31:0] & wmask) | (int_attn_weights[63:32] & ~wmask);
    end
end

// int_B[31:0]
always @(posedge ACLK) begin
    if (ARESET)
        int_B[31:0] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_B_DATA_0)
            int_B[31:0] <= (WDATA[31:0] & wmask) | (int_B[31:0] & ~wmask);
    end
end

// int_T[31:0]
always @(posedge ACLK) begin
    if (ARESET)
        int_T[31:0] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_T_DATA_0)
            int_T[31:0] <= (WDATA[31:0] & wmask) | (int_T[31:0] & ~wmask);
    end
end

// int_CL[31:0]
always @(posedge ACLK) begin
    if (ARESET)
        int_CL[31:0] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_CL_DATA_0)
            int_CL[31:0] <= (WDATA[31:0] & wmask) | (int_CL[31:0] & ~wmask);
    end
end

// int_causal[31:0]
always @(posedge ACLK) begin
    if (ARESET)
        int_causal[31:0] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_CAUSAL_DATA_0)
            int_causal[31:0] <= (WDATA[31:0] & wmask) | (int_causal[31:0] & ~wmask);
    end
end

// int_pl_k_cache[31:0]
always @(posedge ACLK) begin
    if (ARESET)
        int_pl_k_cache[31:0] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_PL_K_CACHE_DATA_0)
            int_pl_k_cache[31:0] <= (WDATA[31:0] & wmask) | (int_pl_k_cache[31:0] & ~wmask);
    end
end

// int_pl_k_cache[63:32]
always @(posedge ACLK) begin
    if (ARESET)
        int_pl_k_cache[63:32] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_PL_K_CACHE_DATA_1)
            int_pl_k_cache[63:32] <= (WDATA[31:0] & wmask) | (int_pl_k_cache[63:32] & ~wmask);
    end
end

// int_pl_v_cache[31:0]
always @(posedge ACLK) begin
    if (ARESET)
        int_pl_v_cache[31:0] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_PL_V_CACHE_DATA_0)
            int_pl_v_cache[31:0] <= (WDATA[31:0] & wmask) | (int_pl_v_cache[31:0] & ~wmask);
    end
end

// int_pl_v_cache[63:32]
always @(posedge ACLK) begin
    if (ARESET)
        int_pl_v_cache[63:32] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_PL_V_CACHE_DATA_1)
            int_pl_v_cache[63:32] <= (WDATA[31:0] & wmask) | (int_pl_v_cache[63:32] & ~wmask);
    end
end

// int_layer_id[31:0]
always @(posedge ACLK) begin
    if (ARESET)
        int_layer_id[31:0] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_LAYER_ID_DATA_0)
            int_layer_id[31:0] <= (WDATA[31:0] & wmask) | (int_layer_id[31:0] & ~wmask);
    end
end

// int_cache_stride[31:0]
always @(posedge ACLK) begin
    if (ARESET)
        int_cache_stride[31:0] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_CACHE_STRIDE_DATA_0)
            int_cache_stride[31:0] <= (WDATA[31:0] & wmask) | (int_cache_stride[31:0] & ~wmask);
    end
end

// int_use_pl_kv[31:0]
always @(posedge ACLK) begin
    if (ARESET)
        int_use_pl_kv[31:0] <= 0;
    else if (ACLK_EN) begin
        if (w_hs && waddr == ADDR_USE_PL_KV_DATA_0)
            int_use_pl_kv[31:0] <= (WDATA[31:0] & wmask) | (int_use_pl_kv[31:0] & ~wmask);
    end
end


//------------------------Memory logic-------------------

endmodule
