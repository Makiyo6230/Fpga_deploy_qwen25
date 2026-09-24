-- ==============================================================
-- Vitis HLS - High-Level Synthesis from C, C++ and OpenCL v2021.1 (64-bit)
-- Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
-- ==============================================================
library IEEE;
use IEEE.STD_LOGIC_1164.all;
use IEEE.NUMERIC_STD.all;

entity qwen25_attn_bf16_control_s_axi is
generic (
    C_S_AXI_ADDR_WIDTH    : INTEGER := 8;
    C_S_AXI_DATA_WIDTH    : INTEGER := 32);
port (
    ACLK                  :in   STD_LOGIC;
    ARESET                :in   STD_LOGIC;
    ACLK_EN               :in   STD_LOGIC;
    AWADDR                :in   STD_LOGIC_VECTOR(C_S_AXI_ADDR_WIDTH-1 downto 0);
    AWVALID               :in   STD_LOGIC;
    AWREADY               :out  STD_LOGIC;
    WDATA                 :in   STD_LOGIC_VECTOR(C_S_AXI_DATA_WIDTH-1 downto 0);
    WSTRB                 :in   STD_LOGIC_VECTOR(C_S_AXI_DATA_WIDTH/8-1 downto 0);
    WVALID                :in   STD_LOGIC;
    WREADY                :out  STD_LOGIC;
    BRESP                 :out  STD_LOGIC_VECTOR(1 downto 0);
    BVALID                :out  STD_LOGIC;
    BREADY                :in   STD_LOGIC;
    ARADDR                :in   STD_LOGIC_VECTOR(C_S_AXI_ADDR_WIDTH-1 downto 0);
    ARVALID               :in   STD_LOGIC;
    ARREADY               :out  STD_LOGIC;
    RDATA                 :out  STD_LOGIC_VECTOR(C_S_AXI_DATA_WIDTH-1 downto 0);
    RRESP                 :out  STD_LOGIC_VECTOR(1 downto 0);
    RVALID                :out  STD_LOGIC;
    RREADY                :in   STD_LOGIC;
    interrupt             :out  STD_LOGIC;
    in_q                  :out  STD_LOGIC_VECTOR(63 downto 0);
    in_k                  :out  STD_LOGIC_VECTOR(63 downto 0);
    in_v                  :out  STD_LOGIC_VECTOR(63 downto 0);
    attn_output           :out  STD_LOGIC_VECTOR(63 downto 0);
    attn_weights          :out  STD_LOGIC_VECTOR(63 downto 0);
    B                     :out  STD_LOGIC_VECTOR(31 downto 0);
    T                     :out  STD_LOGIC_VECTOR(31 downto 0);
    CL                    :out  STD_LOGIC_VECTOR(31 downto 0);
    causal                :out  STD_LOGIC_VECTOR(31 downto 0);
    pl_k_cache            :out  STD_LOGIC_VECTOR(63 downto 0);
    pl_v_cache            :out  STD_LOGIC_VECTOR(63 downto 0);
    layer_id              :out  STD_LOGIC_VECTOR(31 downto 0);
    cache_stride          :out  STD_LOGIC_VECTOR(31 downto 0);
    use_pl_kv             :out  STD_LOGIC_VECTOR(31 downto 0);
    ap_start              :out  STD_LOGIC;
    ap_done               :in   STD_LOGIC;
    ap_ready              :in   STD_LOGIC;
    ap_idle               :in   STD_LOGIC
);
end entity qwen25_attn_bf16_control_s_axi;

-- ------------------------Address Info-------------------
-- 0x00 : Control signals
--        bit 0  - ap_start (Read/Write/COH)
--        bit 1  - ap_done (Read/COR)
--        bit 2  - ap_idle (Read)
--        bit 3  - ap_ready (Read/COR)
--        bit 7  - auto_restart (Read/Write)
--        others - reserved
-- 0x04 : Global Interrupt Enable Register
--        bit 0  - Global Interrupt Enable (Read/Write)
--        others - reserved
-- 0x08 : IP Interrupt Enable Register (Read/Write)
--        bit 0  - enable ap_done interrupt (Read/Write)
--        bit 1  - enable ap_ready interrupt (Read/Write)
--        others - reserved
-- 0x0c : IP Interrupt Status Register (Read/TOW)
--        bit 0  - ap_done (COR/TOW)
--        bit 1  - ap_ready (COR/TOW)
--        others - reserved
-- 0x10 : Data signal of in_q
--        bit 31~0 - in_q[31:0] (Read/Write)
-- 0x14 : Data signal of in_q
--        bit 31~0 - in_q[63:32] (Read/Write)
-- 0x18 : reserved
-- 0x1c : Data signal of in_k
--        bit 31~0 - in_k[31:0] (Read/Write)
-- 0x20 : Data signal of in_k
--        bit 31~0 - in_k[63:32] (Read/Write)
-- 0x24 : reserved
-- 0x28 : Data signal of in_v
--        bit 31~0 - in_v[31:0] (Read/Write)
-- 0x2c : Data signal of in_v
--        bit 31~0 - in_v[63:32] (Read/Write)
-- 0x30 : reserved
-- 0x34 : Data signal of attn_output
--        bit 31~0 - attn_output[31:0] (Read/Write)
-- 0x38 : Data signal of attn_output
--        bit 31~0 - attn_output[63:32] (Read/Write)
-- 0x3c : reserved
-- 0x40 : Data signal of attn_weights
--        bit 31~0 - attn_weights[31:0] (Read/Write)
-- 0x44 : Data signal of attn_weights
--        bit 31~0 - attn_weights[63:32] (Read/Write)
-- 0x48 : reserved
-- 0x4c : Data signal of B
--        bit 31~0 - B[31:0] (Read/Write)
-- 0x50 : reserved
-- 0x54 : Data signal of T
--        bit 31~0 - T[31:0] (Read/Write)
-- 0x58 : reserved
-- 0x5c : Data signal of CL
--        bit 31~0 - CL[31:0] (Read/Write)
-- 0x60 : reserved
-- 0x64 : Data signal of causal
--        bit 31~0 - causal[31:0] (Read/Write)
-- 0x68 : reserved
-- 0x6c : Data signal of pl_k_cache
--        bit 31~0 - pl_k_cache[31:0] (Read/Write)
-- 0x70 : Data signal of pl_k_cache
--        bit 31~0 - pl_k_cache[63:32] (Read/Write)
-- 0x74 : reserved
-- 0x78 : Data signal of pl_v_cache
--        bit 31~0 - pl_v_cache[31:0] (Read/Write)
-- 0x7c : Data signal of pl_v_cache
--        bit 31~0 - pl_v_cache[63:32] (Read/Write)
-- 0x80 : reserved
-- 0x84 : Data signal of layer_id
--        bit 31~0 - layer_id[31:0] (Read/Write)
-- 0x88 : reserved
-- 0x8c : Data signal of cache_stride
--        bit 31~0 - cache_stride[31:0] (Read/Write)
-- 0x90 : reserved
-- 0x94 : Data signal of use_pl_kv
--        bit 31~0 - use_pl_kv[31:0] (Read/Write)
-- 0x98 : reserved
-- (SC = Self Clear, COR = Clear on Read, TOW = Toggle on Write, COH = Clear on Handshake)

architecture behave of qwen25_attn_bf16_control_s_axi is
    type states is (wridle, wrdata, wrresp, wrreset, rdidle, rddata, rdreset);  -- read and write fsm states
    signal wstate  : states := wrreset;
    signal rstate  : states := rdreset;
    signal wnext, rnext: states;
    constant ADDR_AP_CTRL             : INTEGER := 16#00#;
    constant ADDR_GIE                 : INTEGER := 16#04#;
    constant ADDR_IER                 : INTEGER := 16#08#;
    constant ADDR_ISR                 : INTEGER := 16#0c#;
    constant ADDR_IN_Q_DATA_0         : INTEGER := 16#10#;
    constant ADDR_IN_Q_DATA_1         : INTEGER := 16#14#;
    constant ADDR_IN_Q_CTRL           : INTEGER := 16#18#;
    constant ADDR_IN_K_DATA_0         : INTEGER := 16#1c#;
    constant ADDR_IN_K_DATA_1         : INTEGER := 16#20#;
    constant ADDR_IN_K_CTRL           : INTEGER := 16#24#;
    constant ADDR_IN_V_DATA_0         : INTEGER := 16#28#;
    constant ADDR_IN_V_DATA_1         : INTEGER := 16#2c#;
    constant ADDR_IN_V_CTRL           : INTEGER := 16#30#;
    constant ADDR_ATTN_OUTPUT_DATA_0  : INTEGER := 16#34#;
    constant ADDR_ATTN_OUTPUT_DATA_1  : INTEGER := 16#38#;
    constant ADDR_ATTN_OUTPUT_CTRL    : INTEGER := 16#3c#;
    constant ADDR_ATTN_WEIGHTS_DATA_0 : INTEGER := 16#40#;
    constant ADDR_ATTN_WEIGHTS_DATA_1 : INTEGER := 16#44#;
    constant ADDR_ATTN_WEIGHTS_CTRL   : INTEGER := 16#48#;
    constant ADDR_B_DATA_0            : INTEGER := 16#4c#;
    constant ADDR_B_CTRL              : INTEGER := 16#50#;
    constant ADDR_T_DATA_0            : INTEGER := 16#54#;
    constant ADDR_T_CTRL              : INTEGER := 16#58#;
    constant ADDR_CL_DATA_0           : INTEGER := 16#5c#;
    constant ADDR_CL_CTRL             : INTEGER := 16#60#;
    constant ADDR_CAUSAL_DATA_0       : INTEGER := 16#64#;
    constant ADDR_CAUSAL_CTRL         : INTEGER := 16#68#;
    constant ADDR_PL_K_CACHE_DATA_0   : INTEGER := 16#6c#;
    constant ADDR_PL_K_CACHE_DATA_1   : INTEGER := 16#70#;
    constant ADDR_PL_K_CACHE_CTRL     : INTEGER := 16#74#;
    constant ADDR_PL_V_CACHE_DATA_0   : INTEGER := 16#78#;
    constant ADDR_PL_V_CACHE_DATA_1   : INTEGER := 16#7c#;
    constant ADDR_PL_V_CACHE_CTRL     : INTEGER := 16#80#;
    constant ADDR_LAYER_ID_DATA_0     : INTEGER := 16#84#;
    constant ADDR_LAYER_ID_CTRL       : INTEGER := 16#88#;
    constant ADDR_CACHE_STRIDE_DATA_0 : INTEGER := 16#8c#;
    constant ADDR_CACHE_STRIDE_CTRL   : INTEGER := 16#90#;
    constant ADDR_USE_PL_KV_DATA_0    : INTEGER := 16#94#;
    constant ADDR_USE_PL_KV_CTRL      : INTEGER := 16#98#;
    constant ADDR_BITS         : INTEGER := 8;

    signal waddr               : UNSIGNED(ADDR_BITS-1 downto 0);
    signal wmask               : UNSIGNED(C_S_AXI_DATA_WIDTH-1 downto 0);
    signal aw_hs               : STD_LOGIC;
    signal w_hs                : STD_LOGIC;
    signal rdata_data          : UNSIGNED(C_S_AXI_DATA_WIDTH-1 downto 0);
    signal ar_hs               : STD_LOGIC;
    signal raddr               : UNSIGNED(ADDR_BITS-1 downto 0);
    signal AWREADY_t           : STD_LOGIC;
    signal WREADY_t            : STD_LOGIC;
    signal ARREADY_t           : STD_LOGIC;
    signal RVALID_t            : STD_LOGIC;
    -- internal registers
    signal int_ap_idle         : STD_LOGIC := '0';
    signal int_ap_ready        : STD_LOGIC := '0';
    signal task_ap_ready       : STD_LOGIC;
    signal int_ap_done         : STD_LOGIC := '0';
    signal task_ap_done        : STD_LOGIC;
    signal int_task_ap_done    : STD_LOGIC := '0';
    signal int_ap_start        : STD_LOGIC := '0';
    signal int_auto_restart    : STD_LOGIC := '0';
    signal auto_restart_status : STD_LOGIC := '0';
    signal auto_restart_done   : STD_LOGIC;
    signal int_gie             : STD_LOGIC := '0';
    signal int_ier             : UNSIGNED(1 downto 0) := (others => '0');
    signal int_isr             : UNSIGNED(1 downto 0) := (others => '0');
    signal int_in_q            : UNSIGNED(63 downto 0) := (others => '0');
    signal int_in_k            : UNSIGNED(63 downto 0) := (others => '0');
    signal int_in_v            : UNSIGNED(63 downto 0) := (others => '0');
    signal int_attn_output     : UNSIGNED(63 downto 0) := (others => '0');
    signal int_attn_weights    : UNSIGNED(63 downto 0) := (others => '0');
    signal int_B               : UNSIGNED(31 downto 0) := (others => '0');
    signal int_T               : UNSIGNED(31 downto 0) := (others => '0');
    signal int_CL              : UNSIGNED(31 downto 0) := (others => '0');
    signal int_causal          : UNSIGNED(31 downto 0) := (others => '0');
    signal int_pl_k_cache      : UNSIGNED(63 downto 0) := (others => '0');
    signal int_pl_v_cache      : UNSIGNED(63 downto 0) := (others => '0');
    signal int_layer_id        : UNSIGNED(31 downto 0) := (others => '0');
    signal int_cache_stride    : UNSIGNED(31 downto 0) := (others => '0');
    signal int_use_pl_kv       : UNSIGNED(31 downto 0) := (others => '0');


begin
-- ----------------------- Instantiation------------------


-- ----------------------- AXI WRITE ---------------------
    AWREADY_t <=  '1' when wstate = wridle else '0';
    AWREADY   <=  AWREADY_t;
    WREADY_t  <=  '1' when wstate = wrdata else '0';
    WREADY    <=  WREADY_t;
    BRESP     <=  "00";  -- OKAY
    BVALID    <=  '1' when wstate = wrresp else '0';
    wmask     <=  (31 downto 24 => WSTRB(3), 23 downto 16 => WSTRB(2), 15 downto 8 => WSTRB(1), 7 downto 0 => WSTRB(0));
    aw_hs     <=  AWVALID and AWREADY_t;
    w_hs      <=  WVALID and WREADY_t;

    -- write FSM
    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ARESET = '1') then
                wstate <= wrreset;
            elsif (ACLK_EN = '1') then
                wstate <= wnext;
            end if;
        end if;
    end process;

    process (wstate, AWVALID, WVALID, BREADY)
    begin
        case (wstate) is
        when wridle =>
            if (AWVALID = '1') then
                wnext <= wrdata;
            else
                wnext <= wridle;
            end if;
        when wrdata =>
            if (WVALID = '1') then
                wnext <= wrresp;
            else
                wnext <= wrdata;
            end if;
        when wrresp =>
            if (BREADY = '1') then
                wnext <= wridle;
            else
                wnext <= wrresp;
            end if;
        when others =>
            wnext <= wridle;
        end case;
    end process;

    waddr_proc : process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ACLK_EN = '1') then
                if (aw_hs = '1') then
                    waddr <= UNSIGNED(AWADDR(ADDR_BITS-1 downto 0));
                end if;
            end if;
        end if;
    end process;

-- ----------------------- AXI READ ----------------------
    ARREADY_t <= '1' when (rstate = rdidle) else '0';
    ARREADY <= ARREADY_t;
    RDATA   <= STD_LOGIC_VECTOR(rdata_data);
    RRESP   <= "00";  -- OKAY
    RVALID_t  <= '1' when (rstate = rddata) else '0';
    RVALID    <= RVALID_t;
    ar_hs   <= ARVALID and ARREADY_t;
    raddr   <= UNSIGNED(ARADDR(ADDR_BITS-1 downto 0));

    -- read FSM
    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ARESET = '1') then
                rstate <= rdreset;
            elsif (ACLK_EN = '1') then
                rstate <= rnext;
            end if;
        end if;
    end process;

    process (rstate, ARVALID, RREADY, RVALID_t)
    begin
        case (rstate) is
        when rdidle =>
            if (ARVALID = '1') then
                rnext <= rddata;
            else
                rnext <= rdidle;
            end if;
        when rddata =>
            if (RREADY = '1' and RVALID_t = '1') then
                rnext <= rdidle;
            else
                rnext <= rddata;
            end if;
        when others =>
            rnext <= rdidle;
        end case;
    end process;

    rdata_proc : process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ACLK_EN = '1') then
                if (ar_hs = '1') then
                    rdata_data <= (others => '0');
                    case (TO_INTEGER(raddr)) is
                    when ADDR_AP_CTRL =>
                        rdata_data(7) <= int_auto_restart;
                        rdata_data(3) <= int_ap_ready;
                        rdata_data(2) <= int_ap_idle;
                        rdata_data(1) <= int_task_ap_done;
                        rdata_data(0) <= int_ap_start;
                    when ADDR_GIE =>
                        rdata_data(0) <= int_gie;
                    when ADDR_IER =>
                        rdata_data(1 downto 0) <= int_ier;
                    when ADDR_ISR =>
                        rdata_data(1 downto 0) <= int_isr;
                    when ADDR_IN_Q_DATA_0 =>
                        rdata_data <= RESIZE(int_in_q(31 downto 0), 32);
                    when ADDR_IN_Q_DATA_1 =>
                        rdata_data <= RESIZE(int_in_q(63 downto 32), 32);
                    when ADDR_IN_K_DATA_0 =>
                        rdata_data <= RESIZE(int_in_k(31 downto 0), 32);
                    when ADDR_IN_K_DATA_1 =>
                        rdata_data <= RESIZE(int_in_k(63 downto 32), 32);
                    when ADDR_IN_V_DATA_0 =>
                        rdata_data <= RESIZE(int_in_v(31 downto 0), 32);
                    when ADDR_IN_V_DATA_1 =>
                        rdata_data <= RESIZE(int_in_v(63 downto 32), 32);
                    when ADDR_ATTN_OUTPUT_DATA_0 =>
                        rdata_data <= RESIZE(int_attn_output(31 downto 0), 32);
                    when ADDR_ATTN_OUTPUT_DATA_1 =>
                        rdata_data <= RESIZE(int_attn_output(63 downto 32), 32);
                    when ADDR_ATTN_WEIGHTS_DATA_0 =>
                        rdata_data <= RESIZE(int_attn_weights(31 downto 0), 32);
                    when ADDR_ATTN_WEIGHTS_DATA_1 =>
                        rdata_data <= RESIZE(int_attn_weights(63 downto 32), 32);
                    when ADDR_B_DATA_0 =>
                        rdata_data <= RESIZE(int_B(31 downto 0), 32);
                    when ADDR_T_DATA_0 =>
                        rdata_data <= RESIZE(int_T(31 downto 0), 32);
                    when ADDR_CL_DATA_0 =>
                        rdata_data <= RESIZE(int_CL(31 downto 0), 32);
                    when ADDR_CAUSAL_DATA_0 =>
                        rdata_data <= RESIZE(int_causal(31 downto 0), 32);
                    when ADDR_PL_K_CACHE_DATA_0 =>
                        rdata_data <= RESIZE(int_pl_k_cache(31 downto 0), 32);
                    when ADDR_PL_K_CACHE_DATA_1 =>
                        rdata_data <= RESIZE(int_pl_k_cache(63 downto 32), 32);
                    when ADDR_PL_V_CACHE_DATA_0 =>
                        rdata_data <= RESIZE(int_pl_v_cache(31 downto 0), 32);
                    when ADDR_PL_V_CACHE_DATA_1 =>
                        rdata_data <= RESIZE(int_pl_v_cache(63 downto 32), 32);
                    when ADDR_LAYER_ID_DATA_0 =>
                        rdata_data <= RESIZE(int_layer_id(31 downto 0), 32);
                    when ADDR_CACHE_STRIDE_DATA_0 =>
                        rdata_data <= RESIZE(int_cache_stride(31 downto 0), 32);
                    when ADDR_USE_PL_KV_DATA_0 =>
                        rdata_data <= RESIZE(int_use_pl_kv(31 downto 0), 32);
                    when others =>
                        NULL;
                    end case;
                end if;
            end if;
        end if;
    end process;

-- ----------------------- Register logic ----------------
    interrupt            <= int_gie and (int_isr(0) or int_isr(1));
    ap_start             <= int_ap_start;
    task_ap_done         <= (ap_done and not auto_restart_status) or auto_restart_done;
    task_ap_ready        <= ap_ready and not int_auto_restart;
    auto_restart_done    <= auto_restart_status and (ap_idle and not int_ap_idle);
    in_q                 <= STD_LOGIC_VECTOR(int_in_q);
    in_k                 <= STD_LOGIC_VECTOR(int_in_k);
    in_v                 <= STD_LOGIC_VECTOR(int_in_v);
    attn_output          <= STD_LOGIC_VECTOR(int_attn_output);
    attn_weights         <= STD_LOGIC_VECTOR(int_attn_weights);
    B                    <= STD_LOGIC_VECTOR(int_B);
    T                    <= STD_LOGIC_VECTOR(int_T);
    CL                   <= STD_LOGIC_VECTOR(int_CL);
    causal               <= STD_LOGIC_VECTOR(int_causal);
    pl_k_cache           <= STD_LOGIC_VECTOR(int_pl_k_cache);
    pl_v_cache           <= STD_LOGIC_VECTOR(int_pl_v_cache);
    layer_id             <= STD_LOGIC_VECTOR(int_layer_id);
    cache_stride         <= STD_LOGIC_VECTOR(int_cache_stride);
    use_pl_kv            <= STD_LOGIC_VECTOR(int_use_pl_kv);

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ARESET = '1') then
                int_ap_start <= '0';
            elsif (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_AP_CTRL and WSTRB(0) = '1' and WDATA(0) = '1') then
                    int_ap_start <= '1';
                elsif (ap_ready = '1') then
                    int_ap_start <= int_auto_restart; -- clear on handshake/auto restart
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ARESET = '1') then
                int_ap_done <= '0';
            elsif (ACLK_EN = '1') then
                if (true) then
                    int_ap_done <= ap_done;
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ARESET = '1') then
                int_task_ap_done <= '0';
            elsif (ACLK_EN = '1') then
                if (task_ap_done = '1') then
                    int_task_ap_done <= '1';
                elsif (ar_hs = '1' and raddr = ADDR_AP_CTRL) then
                    int_task_ap_done <= '0'; -- clear on read
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ARESET = '1') then
                int_ap_idle <= '0';
            elsif (ACLK_EN = '1') then
                if (true) then
                    int_ap_idle <= ap_idle;
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ARESET = '1') then
                int_ap_ready <= '0';
            elsif (ACLK_EN = '1') then
                if (task_ap_ready = '1') then
                    int_ap_ready <= '1';
                elsif (ar_hs = '1' and raddr = ADDR_AP_CTRL) then
                    int_ap_ready <= '0';
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ARESET = '1') then
                int_auto_restart <= '0';
            elsif (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_AP_CTRL and WSTRB(0) = '1') then
                    int_auto_restart <= WDATA(7);
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ARESET = '1') then
                auto_restart_status <= '0';
            elsif (ACLK_EN = '1') then
                if (int_auto_restart = '1') then
                    auto_restart_status <= '1';
                elsif (ap_idle = '1') then
                    auto_restart_status <= '0';
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ARESET = '1') then
                int_gie <= '0';
            elsif (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_GIE and WSTRB(0) = '1') then
                    int_gie <= WDATA(0);
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ARESET = '1') then
                int_ier <= (others => '0');
            elsif (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_IER and WSTRB(0) = '1') then
                    int_ier <= UNSIGNED(WDATA(1 downto 0));
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ARESET = '1') then
                int_isr(0) <= '0';
            elsif (ACLK_EN = '1') then
                if (int_ier(0) = '1' and ap_done = '1') then
                    int_isr(0) <= '1';
                elsif (w_hs = '1' and waddr = ADDR_ISR and WSTRB(0) = '1') then
                    int_isr(0) <= int_isr(0) xor WDATA(0); -- toggle on write
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ARESET = '1') then
                int_isr(1) <= '0';
            elsif (ACLK_EN = '1') then
                if (int_ier(1) = '1' and ap_ready = '1') then
                    int_isr(1) <= '1';
                elsif (w_hs = '1' and waddr = ADDR_ISR and WSTRB(0) = '1') then
                    int_isr(1) <= int_isr(1) xor WDATA(1); -- toggle on write
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_IN_Q_DATA_0) then
                    int_in_q(31 downto 0) <= (UNSIGNED(WDATA(31 downto 0)) and wmask(31 downto 0)) or ((not wmask(31 downto 0)) and int_in_q(31 downto 0));
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_IN_Q_DATA_1) then
                    int_in_q(63 downto 32) <= (UNSIGNED(WDATA(31 downto 0)) and wmask(31 downto 0)) or ((not wmask(31 downto 0)) and int_in_q(63 downto 32));
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_IN_K_DATA_0) then
                    int_in_k(31 downto 0) <= (UNSIGNED(WDATA(31 downto 0)) and wmask(31 downto 0)) or ((not wmask(31 downto 0)) and int_in_k(31 downto 0));
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_IN_K_DATA_1) then
                    int_in_k(63 downto 32) <= (UNSIGNED(WDATA(31 downto 0)) and wmask(31 downto 0)) or ((not wmask(31 downto 0)) and int_in_k(63 downto 32));
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_IN_V_DATA_0) then
                    int_in_v(31 downto 0) <= (UNSIGNED(WDATA(31 downto 0)) and wmask(31 downto 0)) or ((not wmask(31 downto 0)) and int_in_v(31 downto 0));
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_IN_V_DATA_1) then
                    int_in_v(63 downto 32) <= (UNSIGNED(WDATA(31 downto 0)) and wmask(31 downto 0)) or ((not wmask(31 downto 0)) and int_in_v(63 downto 32));
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_ATTN_OUTPUT_DATA_0) then
                    int_attn_output(31 downto 0) <= (UNSIGNED(WDATA(31 downto 0)) and wmask(31 downto 0)) or ((not wmask(31 downto 0)) and int_attn_output(31 downto 0));
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_ATTN_OUTPUT_DATA_1) then
                    int_attn_output(63 downto 32) <= (UNSIGNED(WDATA(31 downto 0)) and wmask(31 downto 0)) or ((not wmask(31 downto 0)) and int_attn_output(63 downto 32));
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_ATTN_WEIGHTS_DATA_0) then
                    int_attn_weights(31 downto 0) <= (UNSIGNED(WDATA(31 downto 0)) and wmask(31 downto 0)) or ((not wmask(31 downto 0)) and int_attn_weights(31 downto 0));
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_ATTN_WEIGHTS_DATA_1) then
                    int_attn_weights(63 downto 32) <= (UNSIGNED(WDATA(31 downto 0)) and wmask(31 downto 0)) or ((not wmask(31 downto 0)) and int_attn_weights(63 downto 32));
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_B_DATA_0) then
                    int_B(31 downto 0) <= (UNSIGNED(WDATA(31 downto 0)) and wmask(31 downto 0)) or ((not wmask(31 downto 0)) and int_B(31 downto 0));
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_T_DATA_0) then
                    int_T(31 downto 0) <= (UNSIGNED(WDATA(31 downto 0)) and wmask(31 downto 0)) or ((not wmask(31 downto 0)) and int_T(31 downto 0));
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_CL_DATA_0) then
                    int_CL(31 downto 0) <= (UNSIGNED(WDATA(31 downto 0)) and wmask(31 downto 0)) or ((not wmask(31 downto 0)) and int_CL(31 downto 0));
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_CAUSAL_DATA_0) then
                    int_causal(31 downto 0) <= (UNSIGNED(WDATA(31 downto 0)) and wmask(31 downto 0)) or ((not wmask(31 downto 0)) and int_causal(31 downto 0));
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_PL_K_CACHE_DATA_0) then
                    int_pl_k_cache(31 downto 0) <= (UNSIGNED(WDATA(31 downto 0)) and wmask(31 downto 0)) or ((not wmask(31 downto 0)) and int_pl_k_cache(31 downto 0));
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_PL_K_CACHE_DATA_1) then
                    int_pl_k_cache(63 downto 32) <= (UNSIGNED(WDATA(31 downto 0)) and wmask(31 downto 0)) or ((not wmask(31 downto 0)) and int_pl_k_cache(63 downto 32));
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_PL_V_CACHE_DATA_0) then
                    int_pl_v_cache(31 downto 0) <= (UNSIGNED(WDATA(31 downto 0)) and wmask(31 downto 0)) or ((not wmask(31 downto 0)) and int_pl_v_cache(31 downto 0));
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_PL_V_CACHE_DATA_1) then
                    int_pl_v_cache(63 downto 32) <= (UNSIGNED(WDATA(31 downto 0)) and wmask(31 downto 0)) or ((not wmask(31 downto 0)) and int_pl_v_cache(63 downto 32));
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_LAYER_ID_DATA_0) then
                    int_layer_id(31 downto 0) <= (UNSIGNED(WDATA(31 downto 0)) and wmask(31 downto 0)) or ((not wmask(31 downto 0)) and int_layer_id(31 downto 0));
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_CACHE_STRIDE_DATA_0) then
                    int_cache_stride(31 downto 0) <= (UNSIGNED(WDATA(31 downto 0)) and wmask(31 downto 0)) or ((not wmask(31 downto 0)) and int_cache_stride(31 downto 0));
                end if;
            end if;
        end if;
    end process;

    process (ACLK)
    begin
        if (ACLK'event and ACLK = '1') then
            if (ACLK_EN = '1') then
                if (w_hs = '1' and waddr = ADDR_USE_PL_KV_DATA_0) then
                    int_use_pl_kv(31 downto 0) <= (UNSIGNED(WDATA(31 downto 0)) and wmask(31 downto 0)) or ((not wmask(31 downto 0)) and int_use_pl_kv(31 downto 0));
                end if;
            end if;
        end if;
    end process;


-- ----------------------- Memory logic ------------------

end architecture behave;
