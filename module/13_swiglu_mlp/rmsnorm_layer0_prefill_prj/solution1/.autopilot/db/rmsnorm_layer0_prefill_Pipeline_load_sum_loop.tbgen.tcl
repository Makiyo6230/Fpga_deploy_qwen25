set moduleName rmsnorm_layer0_prefill_Pipeline_load_sum_loop
set isTopModule 0
set isCombinational 0
set isDatapathOnly 0
set isPipelined 1
set pipeline_type none
set FunctionProtocol ap_ctrl_hs
set isOneStateSeq 0
set ProfileFlag 0
set StallSigGenFlag 0
set isEnableWaveformDebug 1
set C_modelName {rmsnorm_layer0_prefill_Pipeline_load_sum_loop}
set C_modelType { void 0 }
set C_modelArgList {
	{ gmem0 int 16 regular {axi_master 0}  }
	{ sext_ln113 int 63 regular  }
	{ token_buffer float 32 regular {array 896 { 0 3 } 0 1 }  }
	{ partial_sum_load_15_out float 32 regular {pointer 1}  }
	{ partial_sum_load_14_out float 32 regular {pointer 1}  }
	{ partial_sum_load_13_out float 32 regular {pointer 1}  }
	{ partial_sum_load_12_out float 32 regular {pointer 1}  }
	{ partial_sum_load_11_out float 32 regular {pointer 1}  }
	{ partial_sum_load_10_out float 32 regular {pointer 1}  }
	{ partial_sum_load_9_out float 32 regular {pointer 1}  }
	{ partial_sum_load_8_out float 32 regular {pointer 1}  }
	{ partial_sum_load_7_out float 32 regular {pointer 1}  }
	{ partial_sum_load_6_out float 32 regular {pointer 1}  }
	{ partial_sum_load_5_out float 32 regular {pointer 1}  }
	{ partial_sum_load_4_out float 32 regular {pointer 1}  }
	{ partial_sum_load_3_out float 32 regular {pointer 1}  }
	{ partial_sum_load_2_out float 32 regular {pointer 1}  }
	{ partial_sum_load_1_out float 32 regular {pointer 1}  }
	{ partial_sum_load_out float 32 regular {pointer 1}  }
}
set C_modelArgMapList {[ 
	{ "Name" : "gmem0", "interface" : "axi_master", "bitwidth" : 16, "direction" : "READONLY", "bitSlice":[ {"cElement": [{"cName": "input_r","offset": { "type": "dynamic","port_name": "input_r"},"direction": "READONLY"}]}]} , 
 	{ "Name" : "sext_ln113", "interface" : "wire", "bitwidth" : 63, "direction" : "READONLY"} , 
 	{ "Name" : "token_buffer", "interface" : "memory", "bitwidth" : 32, "direction" : "WRITEONLY"} , 
 	{ "Name" : "partial_sum_load_15_out", "interface" : "wire", "bitwidth" : 32, "direction" : "WRITEONLY"} , 
 	{ "Name" : "partial_sum_load_14_out", "interface" : "wire", "bitwidth" : 32, "direction" : "WRITEONLY"} , 
 	{ "Name" : "partial_sum_load_13_out", "interface" : "wire", "bitwidth" : 32, "direction" : "WRITEONLY"} , 
 	{ "Name" : "partial_sum_load_12_out", "interface" : "wire", "bitwidth" : 32, "direction" : "WRITEONLY"} , 
 	{ "Name" : "partial_sum_load_11_out", "interface" : "wire", "bitwidth" : 32, "direction" : "WRITEONLY"} , 
 	{ "Name" : "partial_sum_load_10_out", "interface" : "wire", "bitwidth" : 32, "direction" : "WRITEONLY"} , 
 	{ "Name" : "partial_sum_load_9_out", "interface" : "wire", "bitwidth" : 32, "direction" : "WRITEONLY"} , 
 	{ "Name" : "partial_sum_load_8_out", "interface" : "wire", "bitwidth" : 32, "direction" : "WRITEONLY"} , 
 	{ "Name" : "partial_sum_load_7_out", "interface" : "wire", "bitwidth" : 32, "direction" : "WRITEONLY"} , 
 	{ "Name" : "partial_sum_load_6_out", "interface" : "wire", "bitwidth" : 32, "direction" : "WRITEONLY"} , 
 	{ "Name" : "partial_sum_load_5_out", "interface" : "wire", "bitwidth" : 32, "direction" : "WRITEONLY"} , 
 	{ "Name" : "partial_sum_load_4_out", "interface" : "wire", "bitwidth" : 32, "direction" : "WRITEONLY"} , 
 	{ "Name" : "partial_sum_load_3_out", "interface" : "wire", "bitwidth" : 32, "direction" : "WRITEONLY"} , 
 	{ "Name" : "partial_sum_load_2_out", "interface" : "wire", "bitwidth" : 32, "direction" : "WRITEONLY"} , 
 	{ "Name" : "partial_sum_load_1_out", "interface" : "wire", "bitwidth" : 32, "direction" : "WRITEONLY"} , 
 	{ "Name" : "partial_sum_load_out", "interface" : "wire", "bitwidth" : 32, "direction" : "WRITEONLY"} ]}
# RTL Port declarations: 
set portNum 97
set portList { 
	{ ap_clk sc_in sc_logic 1 clock -1 } 
	{ ap_rst sc_in sc_logic 1 reset -1 active_high_sync } 
	{ ap_start sc_in sc_logic 1 start -1 } 
	{ ap_done sc_out sc_logic 1 predone -1 } 
	{ ap_idle sc_out sc_logic 1 done -1 } 
	{ ap_ready sc_out sc_logic 1 ready -1 } 
	{ m_axi_gmem0_AWVALID sc_out sc_logic 1 signal 0 } 
	{ m_axi_gmem0_AWREADY sc_in sc_logic 1 signal 0 } 
	{ m_axi_gmem0_AWADDR sc_out sc_lv 64 signal 0 } 
	{ m_axi_gmem0_AWID sc_out sc_lv 1 signal 0 } 
	{ m_axi_gmem0_AWLEN sc_out sc_lv 32 signal 0 } 
	{ m_axi_gmem0_AWSIZE sc_out sc_lv 3 signal 0 } 
	{ m_axi_gmem0_AWBURST sc_out sc_lv 2 signal 0 } 
	{ m_axi_gmem0_AWLOCK sc_out sc_lv 2 signal 0 } 
	{ m_axi_gmem0_AWCACHE sc_out sc_lv 4 signal 0 } 
	{ m_axi_gmem0_AWPROT sc_out sc_lv 3 signal 0 } 
	{ m_axi_gmem0_AWQOS sc_out sc_lv 4 signal 0 } 
	{ m_axi_gmem0_AWREGION sc_out sc_lv 4 signal 0 } 
	{ m_axi_gmem0_AWUSER sc_out sc_lv 1 signal 0 } 
	{ m_axi_gmem0_WVALID sc_out sc_logic 1 signal 0 } 
	{ m_axi_gmem0_WREADY sc_in sc_logic 1 signal 0 } 
	{ m_axi_gmem0_WDATA sc_out sc_lv 16 signal 0 } 
	{ m_axi_gmem0_WSTRB sc_out sc_lv 2 signal 0 } 
	{ m_axi_gmem0_WLAST sc_out sc_logic 1 signal 0 } 
	{ m_axi_gmem0_WID sc_out sc_lv 1 signal 0 } 
	{ m_axi_gmem0_WUSER sc_out sc_lv 1 signal 0 } 
	{ m_axi_gmem0_ARVALID sc_out sc_logic 1 signal 0 } 
	{ m_axi_gmem0_ARREADY sc_in sc_logic 1 signal 0 } 
	{ m_axi_gmem0_ARADDR sc_out sc_lv 64 signal 0 } 
	{ m_axi_gmem0_ARID sc_out sc_lv 1 signal 0 } 
	{ m_axi_gmem0_ARLEN sc_out sc_lv 32 signal 0 } 
	{ m_axi_gmem0_ARSIZE sc_out sc_lv 3 signal 0 } 
	{ m_axi_gmem0_ARBURST sc_out sc_lv 2 signal 0 } 
	{ m_axi_gmem0_ARLOCK sc_out sc_lv 2 signal 0 } 
	{ m_axi_gmem0_ARCACHE sc_out sc_lv 4 signal 0 } 
	{ m_axi_gmem0_ARPROT sc_out sc_lv 3 signal 0 } 
	{ m_axi_gmem0_ARQOS sc_out sc_lv 4 signal 0 } 
	{ m_axi_gmem0_ARREGION sc_out sc_lv 4 signal 0 } 
	{ m_axi_gmem0_ARUSER sc_out sc_lv 1 signal 0 } 
	{ m_axi_gmem0_RVALID sc_in sc_logic 1 signal 0 } 
	{ m_axi_gmem0_RREADY sc_out sc_logic 1 signal 0 } 
	{ m_axi_gmem0_RDATA sc_in sc_lv 16 signal 0 } 
	{ m_axi_gmem0_RLAST sc_in sc_logic 1 signal 0 } 
	{ m_axi_gmem0_RID sc_in sc_lv 1 signal 0 } 
	{ m_axi_gmem0_RUSER sc_in sc_lv 1 signal 0 } 
	{ m_axi_gmem0_RRESP sc_in sc_lv 2 signal 0 } 
	{ m_axi_gmem0_BVALID sc_in sc_logic 1 signal 0 } 
	{ m_axi_gmem0_BREADY sc_out sc_logic 1 signal 0 } 
	{ m_axi_gmem0_BRESP sc_in sc_lv 2 signal 0 } 
	{ m_axi_gmem0_BID sc_in sc_lv 1 signal 0 } 
	{ m_axi_gmem0_BUSER sc_in sc_lv 1 signal 0 } 
	{ sext_ln113 sc_in sc_lv 63 signal 1 } 
	{ token_buffer_address0 sc_out sc_lv 10 signal 2 } 
	{ token_buffer_ce0 sc_out sc_logic 1 signal 2 } 
	{ token_buffer_we0 sc_out sc_logic 1 signal 2 } 
	{ token_buffer_d0 sc_out sc_lv 32 signal 2 } 
	{ partial_sum_load_15_out sc_out sc_lv 32 signal 3 } 
	{ partial_sum_load_15_out_ap_vld sc_out sc_logic 1 outvld 3 } 
	{ partial_sum_load_14_out sc_out sc_lv 32 signal 4 } 
	{ partial_sum_load_14_out_ap_vld sc_out sc_logic 1 outvld 4 } 
	{ partial_sum_load_13_out sc_out sc_lv 32 signal 5 } 
	{ partial_sum_load_13_out_ap_vld sc_out sc_logic 1 outvld 5 } 
	{ partial_sum_load_12_out sc_out sc_lv 32 signal 6 } 
	{ partial_sum_load_12_out_ap_vld sc_out sc_logic 1 outvld 6 } 
	{ partial_sum_load_11_out sc_out sc_lv 32 signal 7 } 
	{ partial_sum_load_11_out_ap_vld sc_out sc_logic 1 outvld 7 } 
	{ partial_sum_load_10_out sc_out sc_lv 32 signal 8 } 
	{ partial_sum_load_10_out_ap_vld sc_out sc_logic 1 outvld 8 } 
	{ partial_sum_load_9_out sc_out sc_lv 32 signal 9 } 
	{ partial_sum_load_9_out_ap_vld sc_out sc_logic 1 outvld 9 } 
	{ partial_sum_load_8_out sc_out sc_lv 32 signal 10 } 
	{ partial_sum_load_8_out_ap_vld sc_out sc_logic 1 outvld 10 } 
	{ partial_sum_load_7_out sc_out sc_lv 32 signal 11 } 
	{ partial_sum_load_7_out_ap_vld sc_out sc_logic 1 outvld 11 } 
	{ partial_sum_load_6_out sc_out sc_lv 32 signal 12 } 
	{ partial_sum_load_6_out_ap_vld sc_out sc_logic 1 outvld 12 } 
	{ partial_sum_load_5_out sc_out sc_lv 32 signal 13 } 
	{ partial_sum_load_5_out_ap_vld sc_out sc_logic 1 outvld 13 } 
	{ partial_sum_load_4_out sc_out sc_lv 32 signal 14 } 
	{ partial_sum_load_4_out_ap_vld sc_out sc_logic 1 outvld 14 } 
	{ partial_sum_load_3_out sc_out sc_lv 32 signal 15 } 
	{ partial_sum_load_3_out_ap_vld sc_out sc_logic 1 outvld 15 } 
	{ partial_sum_load_2_out sc_out sc_lv 32 signal 16 } 
	{ partial_sum_load_2_out_ap_vld sc_out sc_logic 1 outvld 16 } 
	{ partial_sum_load_1_out sc_out sc_lv 32 signal 17 } 
	{ partial_sum_load_1_out_ap_vld sc_out sc_logic 1 outvld 17 } 
	{ partial_sum_load_out sc_out sc_lv 32 signal 18 } 
	{ partial_sum_load_out_ap_vld sc_out sc_logic 1 outvld 18 } 
	{ grp_fu_276_p_din0 sc_out sc_lv 32 signal -1 } 
	{ grp_fu_276_p_din1 sc_out sc_lv 32 signal -1 } 
	{ grp_fu_276_p_opcode sc_out sc_lv 2 signal -1 } 
	{ grp_fu_276_p_dout0 sc_in sc_lv 32 signal -1 } 
	{ grp_fu_276_p_ce sc_out sc_logic 1 signal -1 } 
	{ grp_fu_706_p_din0 sc_out sc_lv 32 signal -1 } 
	{ grp_fu_706_p_din1 sc_out sc_lv 32 signal -1 } 
	{ grp_fu_706_p_dout0 sc_in sc_lv 32 signal -1 } 
	{ grp_fu_706_p_ce sc_out sc_logic 1 signal -1 } 
}
set NewPortList {[ 
	{ "name": "ap_clk", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "clock", "bundle":{"name": "ap_clk", "role": "default" }} , 
 	{ "name": "ap_rst", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "reset", "bundle":{"name": "ap_rst", "role": "default" }} , 
 	{ "name": "ap_start", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "start", "bundle":{"name": "ap_start", "role": "default" }} , 
 	{ "name": "ap_done", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "predone", "bundle":{"name": "ap_done", "role": "default" }} , 
 	{ "name": "ap_idle", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "done", "bundle":{"name": "ap_idle", "role": "default" }} , 
 	{ "name": "ap_ready", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "ready", "bundle":{"name": "ap_ready", "role": "default" }} , 
 	{ "name": "m_axi_gmem0_AWVALID", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem0", "role": "AWVALID" }} , 
 	{ "name": "m_axi_gmem0_AWREADY", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem0", "role": "AWREADY" }} , 
 	{ "name": "m_axi_gmem0_AWADDR", "direction": "out", "datatype": "sc_lv", "bitwidth":64, "type": "signal", "bundle":{"name": "gmem0", "role": "AWADDR" }} , 
 	{ "name": "m_axi_gmem0_AWID", "direction": "out", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem0", "role": "AWID" }} , 
 	{ "name": "m_axi_gmem0_AWLEN", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "gmem0", "role": "AWLEN" }} , 
 	{ "name": "m_axi_gmem0_AWSIZE", "direction": "out", "datatype": "sc_lv", "bitwidth":3, "type": "signal", "bundle":{"name": "gmem0", "role": "AWSIZE" }} , 
 	{ "name": "m_axi_gmem0_AWBURST", "direction": "out", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "gmem0", "role": "AWBURST" }} , 
 	{ "name": "m_axi_gmem0_AWLOCK", "direction": "out", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "gmem0", "role": "AWLOCK" }} , 
 	{ "name": "m_axi_gmem0_AWCACHE", "direction": "out", "datatype": "sc_lv", "bitwidth":4, "type": "signal", "bundle":{"name": "gmem0", "role": "AWCACHE" }} , 
 	{ "name": "m_axi_gmem0_AWPROT", "direction": "out", "datatype": "sc_lv", "bitwidth":3, "type": "signal", "bundle":{"name": "gmem0", "role": "AWPROT" }} , 
 	{ "name": "m_axi_gmem0_AWQOS", "direction": "out", "datatype": "sc_lv", "bitwidth":4, "type": "signal", "bundle":{"name": "gmem0", "role": "AWQOS" }} , 
 	{ "name": "m_axi_gmem0_AWREGION", "direction": "out", "datatype": "sc_lv", "bitwidth":4, "type": "signal", "bundle":{"name": "gmem0", "role": "AWREGION" }} , 
 	{ "name": "m_axi_gmem0_AWUSER", "direction": "out", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem0", "role": "AWUSER" }} , 
 	{ "name": "m_axi_gmem0_WVALID", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem0", "role": "WVALID" }} , 
 	{ "name": "m_axi_gmem0_WREADY", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem0", "role": "WREADY" }} , 
 	{ "name": "m_axi_gmem0_WDATA", "direction": "out", "datatype": "sc_lv", "bitwidth":16, "type": "signal", "bundle":{"name": "gmem0", "role": "WDATA" }} , 
 	{ "name": "m_axi_gmem0_WSTRB", "direction": "out", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "gmem0", "role": "WSTRB" }} , 
 	{ "name": "m_axi_gmem0_WLAST", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem0", "role": "WLAST" }} , 
 	{ "name": "m_axi_gmem0_WID", "direction": "out", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem0", "role": "WID" }} , 
 	{ "name": "m_axi_gmem0_WUSER", "direction": "out", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem0", "role": "WUSER" }} , 
 	{ "name": "m_axi_gmem0_ARVALID", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem0", "role": "ARVALID" }} , 
 	{ "name": "m_axi_gmem0_ARREADY", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem0", "role": "ARREADY" }} , 
 	{ "name": "m_axi_gmem0_ARADDR", "direction": "out", "datatype": "sc_lv", "bitwidth":64, "type": "signal", "bundle":{"name": "gmem0", "role": "ARADDR" }} , 
 	{ "name": "m_axi_gmem0_ARID", "direction": "out", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem0", "role": "ARID" }} , 
 	{ "name": "m_axi_gmem0_ARLEN", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "gmem0", "role": "ARLEN" }} , 
 	{ "name": "m_axi_gmem0_ARSIZE", "direction": "out", "datatype": "sc_lv", "bitwidth":3, "type": "signal", "bundle":{"name": "gmem0", "role": "ARSIZE" }} , 
 	{ "name": "m_axi_gmem0_ARBURST", "direction": "out", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "gmem0", "role": "ARBURST" }} , 
 	{ "name": "m_axi_gmem0_ARLOCK", "direction": "out", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "gmem0", "role": "ARLOCK" }} , 
 	{ "name": "m_axi_gmem0_ARCACHE", "direction": "out", "datatype": "sc_lv", "bitwidth":4, "type": "signal", "bundle":{"name": "gmem0", "role": "ARCACHE" }} , 
 	{ "name": "m_axi_gmem0_ARPROT", "direction": "out", "datatype": "sc_lv", "bitwidth":3, "type": "signal", "bundle":{"name": "gmem0", "role": "ARPROT" }} , 
 	{ "name": "m_axi_gmem0_ARQOS", "direction": "out", "datatype": "sc_lv", "bitwidth":4, "type": "signal", "bundle":{"name": "gmem0", "role": "ARQOS" }} , 
 	{ "name": "m_axi_gmem0_ARREGION", "direction": "out", "datatype": "sc_lv", "bitwidth":4, "type": "signal", "bundle":{"name": "gmem0", "role": "ARREGION" }} , 
 	{ "name": "m_axi_gmem0_ARUSER", "direction": "out", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem0", "role": "ARUSER" }} , 
 	{ "name": "m_axi_gmem0_RVALID", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem0", "role": "RVALID" }} , 
 	{ "name": "m_axi_gmem0_RREADY", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem0", "role": "RREADY" }} , 
 	{ "name": "m_axi_gmem0_RDATA", "direction": "in", "datatype": "sc_lv", "bitwidth":16, "type": "signal", "bundle":{"name": "gmem0", "role": "RDATA" }} , 
 	{ "name": "m_axi_gmem0_RLAST", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem0", "role": "RLAST" }} , 
 	{ "name": "m_axi_gmem0_RID", "direction": "in", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem0", "role": "RID" }} , 
 	{ "name": "m_axi_gmem0_RUSER", "direction": "in", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem0", "role": "RUSER" }} , 
 	{ "name": "m_axi_gmem0_RRESP", "direction": "in", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "gmem0", "role": "RRESP" }} , 
 	{ "name": "m_axi_gmem0_BVALID", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem0", "role": "BVALID" }} , 
 	{ "name": "m_axi_gmem0_BREADY", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem0", "role": "BREADY" }} , 
 	{ "name": "m_axi_gmem0_BRESP", "direction": "in", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "gmem0", "role": "BRESP" }} , 
 	{ "name": "m_axi_gmem0_BID", "direction": "in", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem0", "role": "BID" }} , 
 	{ "name": "m_axi_gmem0_BUSER", "direction": "in", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem0", "role": "BUSER" }} , 
 	{ "name": "sext_ln113", "direction": "in", "datatype": "sc_lv", "bitwidth":63, "type": "signal", "bundle":{"name": "sext_ln113", "role": "default" }} , 
 	{ "name": "token_buffer_address0", "direction": "out", "datatype": "sc_lv", "bitwidth":10, "type": "signal", "bundle":{"name": "token_buffer", "role": "address0" }} , 
 	{ "name": "token_buffer_ce0", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "token_buffer", "role": "ce0" }} , 
 	{ "name": "token_buffer_we0", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "token_buffer", "role": "we0" }} , 
 	{ "name": "token_buffer_d0", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "token_buffer", "role": "d0" }} , 
 	{ "name": "partial_sum_load_15_out", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "partial_sum_load_15_out", "role": "default" }} , 
 	{ "name": "partial_sum_load_15_out_ap_vld", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "outvld", "bundle":{"name": "partial_sum_load_15_out", "role": "ap_vld" }} , 
 	{ "name": "partial_sum_load_14_out", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "partial_sum_load_14_out", "role": "default" }} , 
 	{ "name": "partial_sum_load_14_out_ap_vld", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "outvld", "bundle":{"name": "partial_sum_load_14_out", "role": "ap_vld" }} , 
 	{ "name": "partial_sum_load_13_out", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "partial_sum_load_13_out", "role": "default" }} , 
 	{ "name": "partial_sum_load_13_out_ap_vld", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "outvld", "bundle":{"name": "partial_sum_load_13_out", "role": "ap_vld" }} , 
 	{ "name": "partial_sum_load_12_out", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "partial_sum_load_12_out", "role": "default" }} , 
 	{ "name": "partial_sum_load_12_out_ap_vld", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "outvld", "bundle":{"name": "partial_sum_load_12_out", "role": "ap_vld" }} , 
 	{ "name": "partial_sum_load_11_out", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "partial_sum_load_11_out", "role": "default" }} , 
 	{ "name": "partial_sum_load_11_out_ap_vld", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "outvld", "bundle":{"name": "partial_sum_load_11_out", "role": "ap_vld" }} , 
 	{ "name": "partial_sum_load_10_out", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "partial_sum_load_10_out", "role": "default" }} , 
 	{ "name": "partial_sum_load_10_out_ap_vld", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "outvld", "bundle":{"name": "partial_sum_load_10_out", "role": "ap_vld" }} , 
 	{ "name": "partial_sum_load_9_out", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "partial_sum_load_9_out", "role": "default" }} , 
 	{ "name": "partial_sum_load_9_out_ap_vld", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "outvld", "bundle":{"name": "partial_sum_load_9_out", "role": "ap_vld" }} , 
 	{ "name": "partial_sum_load_8_out", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "partial_sum_load_8_out", "role": "default" }} , 
 	{ "name": "partial_sum_load_8_out_ap_vld", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "outvld", "bundle":{"name": "partial_sum_load_8_out", "role": "ap_vld" }} , 
 	{ "name": "partial_sum_load_7_out", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "partial_sum_load_7_out", "role": "default" }} , 
 	{ "name": "partial_sum_load_7_out_ap_vld", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "outvld", "bundle":{"name": "partial_sum_load_7_out", "role": "ap_vld" }} , 
 	{ "name": "partial_sum_load_6_out", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "partial_sum_load_6_out", "role": "default" }} , 
 	{ "name": "partial_sum_load_6_out_ap_vld", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "outvld", "bundle":{"name": "partial_sum_load_6_out", "role": "ap_vld" }} , 
 	{ "name": "partial_sum_load_5_out", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "partial_sum_load_5_out", "role": "default" }} , 
 	{ "name": "partial_sum_load_5_out_ap_vld", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "outvld", "bundle":{"name": "partial_sum_load_5_out", "role": "ap_vld" }} , 
 	{ "name": "partial_sum_load_4_out", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "partial_sum_load_4_out", "role": "default" }} , 
 	{ "name": "partial_sum_load_4_out_ap_vld", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "outvld", "bundle":{"name": "partial_sum_load_4_out", "role": "ap_vld" }} , 
 	{ "name": "partial_sum_load_3_out", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "partial_sum_load_3_out", "role": "default" }} , 
 	{ "name": "partial_sum_load_3_out_ap_vld", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "outvld", "bundle":{"name": "partial_sum_load_3_out", "role": "ap_vld" }} , 
 	{ "name": "partial_sum_load_2_out", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "partial_sum_load_2_out", "role": "default" }} , 
 	{ "name": "partial_sum_load_2_out_ap_vld", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "outvld", "bundle":{"name": "partial_sum_load_2_out", "role": "ap_vld" }} , 
 	{ "name": "partial_sum_load_1_out", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "partial_sum_load_1_out", "role": "default" }} , 
 	{ "name": "partial_sum_load_1_out_ap_vld", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "outvld", "bundle":{"name": "partial_sum_load_1_out", "role": "ap_vld" }} , 
 	{ "name": "partial_sum_load_out", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "partial_sum_load_out", "role": "default" }} , 
 	{ "name": "partial_sum_load_out_ap_vld", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "outvld", "bundle":{"name": "partial_sum_load_out", "role": "ap_vld" }} , 
 	{ "name": "grp_fu_276_p_din0", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "grp_fu_276_p_din0", "role": "default" }} , 
 	{ "name": "grp_fu_276_p_din1", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "grp_fu_276_p_din1", "role": "default" }} , 
 	{ "name": "grp_fu_276_p_opcode", "direction": "out", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "grp_fu_276_p_opcode", "role": "default" }} , 
 	{ "name": "grp_fu_276_p_dout0", "direction": "in", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "grp_fu_276_p_dout0", "role": "default" }} , 
 	{ "name": "grp_fu_276_p_ce", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "grp_fu_276_p_ce", "role": "default" }} , 
 	{ "name": "grp_fu_706_p_din0", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "grp_fu_706_p_din0", "role": "default" }} , 
 	{ "name": "grp_fu_706_p_din1", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "grp_fu_706_p_din1", "role": "default" }} , 
 	{ "name": "grp_fu_706_p_dout0", "direction": "in", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "grp_fu_706_p_dout0", "role": "default" }} , 
 	{ "name": "grp_fu_706_p_ce", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "grp_fu_706_p_ce", "role": "default" }}  ]}

set RtlHierarchyInfo {[
	{"ID" : "0", "Level" : "0", "Path" : "`AUTOTB_DUT_INST", "Parent" : "", "Child" : ["1", "2"],
		"CDFG" : "rmsnorm_layer0_prefill_Pipeline_load_sum_loop",
		"Protocol" : "ap_ctrl_hs",
		"ControlExist" : "1", "ap_start" : "1", "ap_ready" : "1", "ap_done" : "1", "ap_continue" : "0", "ap_idle" : "1", "real_start" : "0",
		"Pipeline" : "None", "UnalignedPipeline" : "0", "RewindPipeline" : "0", "ProcessNetwork" : "0",
		"II" : "0",
		"VariableLatency" : "1", "ExactLatency" : "-1", "EstimateLatencyMin" : "2695", "EstimateLatencyMax" : "2695",
		"Combinational" : "0",
		"Datapath" : "0",
		"ClockEnable" : "0",
		"HasSubDataflow" : "0",
		"InDataflowNetwork" : "0",
		"HasNonBlockingOperation" : "0",
		"Port" : [
			{"Name" : "gmem0", "Type" : "MAXI", "Direction" : "I",
				"BlockSignal" : [
					{"Name" : "gmem0_blk_n_R", "Type" : "RtlSignal"}]},
			{"Name" : "sext_ln113", "Type" : "None", "Direction" : "I"},
			{"Name" : "token_buffer", "Type" : "Memory", "Direction" : "O"},
			{"Name" : "partial_sum_load_15_out", "Type" : "Vld", "Direction" : "O"},
			{"Name" : "partial_sum_load_14_out", "Type" : "Vld", "Direction" : "O"},
			{"Name" : "partial_sum_load_13_out", "Type" : "Vld", "Direction" : "O"},
			{"Name" : "partial_sum_load_12_out", "Type" : "Vld", "Direction" : "O"},
			{"Name" : "partial_sum_load_11_out", "Type" : "Vld", "Direction" : "O"},
			{"Name" : "partial_sum_load_10_out", "Type" : "Vld", "Direction" : "O"},
			{"Name" : "partial_sum_load_9_out", "Type" : "Vld", "Direction" : "O"},
			{"Name" : "partial_sum_load_8_out", "Type" : "Vld", "Direction" : "O"},
			{"Name" : "partial_sum_load_7_out", "Type" : "Vld", "Direction" : "O"},
			{"Name" : "partial_sum_load_6_out", "Type" : "Vld", "Direction" : "O"},
			{"Name" : "partial_sum_load_5_out", "Type" : "Vld", "Direction" : "O"},
			{"Name" : "partial_sum_load_4_out", "Type" : "Vld", "Direction" : "O"},
			{"Name" : "partial_sum_load_3_out", "Type" : "Vld", "Direction" : "O"},
			{"Name" : "partial_sum_load_2_out", "Type" : "Vld", "Direction" : "O"},
			{"Name" : "partial_sum_load_1_out", "Type" : "Vld", "Direction" : "O"},
			{"Name" : "partial_sum_load_out", "Type" : "Vld", "Direction" : "O"}],
		"Loop" : [
			{"Name" : "load_sum_loop", "PipelineType" : "UPC",
				"LoopDec" : {"FSMBitwidth" : "3", "FirstState" : "ap_ST_fsm_pp0_stage0", "FirstStateIter" : "ap_enable_reg_pp0_iter0", "FirstStateBlock" : "ap_block_pp0_stage0_subdone", "LastState" : "ap_ST_fsm_pp0_stage2", "LastStateIter" : "ap_enable_reg_pp0_iter2", "LastStateBlock" : "ap_block_pp0_stage2_subdone", "QuitState" : "ap_ST_fsm_pp0_stage2", "QuitStateIter" : "ap_enable_reg_pp0_iter2", "QuitStateBlock" : "ap_block_pp0_stage2_subdone", "OneDepthLoop" : "0", "has_ap_ctrl" : "1", "has_continue" : "0"}}]},
	{"ID" : "1", "Level" : "1", "Path" : "`AUTOTB_DUT_INST.mux_164_32_1_1_U6", "Parent" : "0"},
	{"ID" : "2", "Level" : "1", "Path" : "`AUTOTB_DUT_INST.flow_control_loop_pipe_sequential_init_U", "Parent" : "0"}]}


set ArgLastReadFirstWriteLatency {
	rmsnorm_layer0_prefill_Pipeline_load_sum_loop {
		gmem0 {Type I LastRead 1 FirstWrite -1}
		sext_ln113 {Type I LastRead 0 FirstWrite -1}
		token_buffer {Type O LastRead -1 FirstWrite 2}
		partial_sum_load_15_out {Type O LastRead -1 FirstWrite 5}
		partial_sum_load_14_out {Type O LastRead -1 FirstWrite 5}
		partial_sum_load_13_out {Type O LastRead -1 FirstWrite 5}
		partial_sum_load_12_out {Type O LastRead -1 FirstWrite 5}
		partial_sum_load_11_out {Type O LastRead -1 FirstWrite 5}
		partial_sum_load_10_out {Type O LastRead -1 FirstWrite 5}
		partial_sum_load_9_out {Type O LastRead -1 FirstWrite 5}
		partial_sum_load_8_out {Type O LastRead -1 FirstWrite 5}
		partial_sum_load_7_out {Type O LastRead -1 FirstWrite 5}
		partial_sum_load_6_out {Type O LastRead -1 FirstWrite 5}
		partial_sum_load_5_out {Type O LastRead -1 FirstWrite 5}
		partial_sum_load_4_out {Type O LastRead -1 FirstWrite 5}
		partial_sum_load_3_out {Type O LastRead -1 FirstWrite 5}
		partial_sum_load_2_out {Type O LastRead -1 FirstWrite 5}
		partial_sum_load_1_out {Type O LastRead -1 FirstWrite 5}
		partial_sum_load_out {Type O LastRead -1 FirstWrite 5}}}

set hasDtUnsupportedChannel 0

set PerformanceInfo {[
	{"Name" : "Latency", "Min" : "2695", "Max" : "2695"}
	, {"Name" : "Interval", "Min" : "2695", "Max" : "2695"}
]}

set PipelineEnableSignalInfo {[
	{"Pipeline" : "0", "EnableSignal" : "ap_enable_pp0"}
]}

set Spec2ImplPortList { 
	gmem0 { m_axi {  { m_axi_gmem0_AWVALID VALID 1 1 }  { m_axi_gmem0_AWREADY READY 0 1 }  { m_axi_gmem0_AWADDR ADDR 1 64 }  { m_axi_gmem0_AWID ID 1 1 }  { m_axi_gmem0_AWLEN LEN 1 32 }  { m_axi_gmem0_AWSIZE SIZE 1 3 }  { m_axi_gmem0_AWBURST BURST 1 2 }  { m_axi_gmem0_AWLOCK LOCK 1 2 }  { m_axi_gmem0_AWCACHE CACHE 1 4 }  { m_axi_gmem0_AWPROT PROT 1 3 }  { m_axi_gmem0_AWQOS QOS 1 4 }  { m_axi_gmem0_AWREGION REGION 1 4 }  { m_axi_gmem0_AWUSER USER 1 1 }  { m_axi_gmem0_WVALID VALID 1 1 }  { m_axi_gmem0_WREADY READY 0 1 }  { m_axi_gmem0_WDATA DATA 1 16 }  { m_axi_gmem0_WSTRB STRB 1 2 }  { m_axi_gmem0_WLAST LAST 1 1 }  { m_axi_gmem0_WID ID 1 1 }  { m_axi_gmem0_WUSER USER 1 1 }  { m_axi_gmem0_ARVALID VALID 1 1 }  { m_axi_gmem0_ARREADY READY 0 1 }  { m_axi_gmem0_ARADDR ADDR 1 64 }  { m_axi_gmem0_ARID ID 1 1 }  { m_axi_gmem0_ARLEN LEN 1 32 }  { m_axi_gmem0_ARSIZE SIZE 1 3 }  { m_axi_gmem0_ARBURST BURST 1 2 }  { m_axi_gmem0_ARLOCK LOCK 1 2 }  { m_axi_gmem0_ARCACHE CACHE 1 4 }  { m_axi_gmem0_ARPROT PROT 1 3 }  { m_axi_gmem0_ARQOS QOS 1 4 }  { m_axi_gmem0_ARREGION REGION 1 4 }  { m_axi_gmem0_ARUSER USER 1 1 }  { m_axi_gmem0_RVALID VALID 0 1 }  { m_axi_gmem0_RREADY READY 1 1 }  { m_axi_gmem0_RDATA DATA 0 16 }  { m_axi_gmem0_RLAST LAST 0 1 }  { m_axi_gmem0_RID ID 0 1 }  { m_axi_gmem0_RUSER USER 0 1 }  { m_axi_gmem0_RRESP RESP 0 2 }  { m_axi_gmem0_BVALID VALID 0 1 }  { m_axi_gmem0_BREADY READY 1 1 }  { m_axi_gmem0_BRESP RESP 0 2 }  { m_axi_gmem0_BID ID 0 1 }  { m_axi_gmem0_BUSER USER 0 1 } } }
	sext_ln113 { ap_none {  { sext_ln113 in_data 0 63 } } }
	token_buffer { ap_memory {  { token_buffer_address0 mem_address 1 10 }  { token_buffer_ce0 mem_ce 1 1 }  { token_buffer_we0 mem_we 1 1 }  { token_buffer_d0 mem_din 1 32 } } }
	partial_sum_load_15_out { ap_vld {  { partial_sum_load_15_out out_data 1 32 }  { partial_sum_load_15_out_ap_vld out_vld 1 1 } } }
	partial_sum_load_14_out { ap_vld {  { partial_sum_load_14_out out_data 1 32 }  { partial_sum_load_14_out_ap_vld out_vld 1 1 } } }
	partial_sum_load_13_out { ap_vld {  { partial_sum_load_13_out out_data 1 32 }  { partial_sum_load_13_out_ap_vld out_vld 1 1 } } }
	partial_sum_load_12_out { ap_vld {  { partial_sum_load_12_out out_data 1 32 }  { partial_sum_load_12_out_ap_vld out_vld 1 1 } } }
	partial_sum_load_11_out { ap_vld {  { partial_sum_load_11_out out_data 1 32 }  { partial_sum_load_11_out_ap_vld out_vld 1 1 } } }
	partial_sum_load_10_out { ap_vld {  { partial_sum_load_10_out out_data 1 32 }  { partial_sum_load_10_out_ap_vld out_vld 1 1 } } }
	partial_sum_load_9_out { ap_vld {  { partial_sum_load_9_out out_data 1 32 }  { partial_sum_load_9_out_ap_vld out_vld 1 1 } } }
	partial_sum_load_8_out { ap_vld {  { partial_sum_load_8_out out_data 1 32 }  { partial_sum_load_8_out_ap_vld out_vld 1 1 } } }
	partial_sum_load_7_out { ap_vld {  { partial_sum_load_7_out out_data 1 32 }  { partial_sum_load_7_out_ap_vld out_vld 1 1 } } }
	partial_sum_load_6_out { ap_vld {  { partial_sum_load_6_out out_data 1 32 }  { partial_sum_load_6_out_ap_vld out_vld 1 1 } } }
	partial_sum_load_5_out { ap_vld {  { partial_sum_load_5_out out_data 1 32 }  { partial_sum_load_5_out_ap_vld out_vld 1 1 } } }
	partial_sum_load_4_out { ap_vld {  { partial_sum_load_4_out out_data 1 32 }  { partial_sum_load_4_out_ap_vld out_vld 1 1 } } }
	partial_sum_load_3_out { ap_vld {  { partial_sum_load_3_out out_data 1 32 }  { partial_sum_load_3_out_ap_vld out_vld 1 1 } } }
	partial_sum_load_2_out { ap_vld {  { partial_sum_load_2_out out_data 1 32 }  { partial_sum_load_2_out_ap_vld out_vld 1 1 } } }
	partial_sum_load_1_out { ap_vld {  { partial_sum_load_1_out out_data 1 32 }  { partial_sum_load_1_out_ap_vld out_vld 1 1 } } }
	partial_sum_load_out { ap_vld {  { partial_sum_load_out out_data 1 32 }  { partial_sum_load_out_ap_vld out_vld 1 1 } } }
}
