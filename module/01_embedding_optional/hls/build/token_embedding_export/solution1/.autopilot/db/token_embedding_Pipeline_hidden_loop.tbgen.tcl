set moduleName token_embedding_Pipeline_hidden_loop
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
set C_modelName {token_embedding_Pipeline_hidden_loop}
set C_modelType { void 0 }
set C_modelArgList {
	{ cols int 32 regular  }
	{ sext_ln50 int 32 regular  }
	{ embedding_table int 64 regular  }
	{ gmem_weight int 16 regular {axi_master 0}  }
	{ trunc_ln58_2 int 2 regular  }
	{ gmem_io int 32 regular {axi_master 1}  }
	{ phi_mul int 63 regular  }
	{ output_r int 64 regular  }
	{ valid_token int 1 regular  }
}
set C_modelArgMapList {[ 
	{ "Name" : "cols", "interface" : "wire", "bitwidth" : 32, "direction" : "READONLY"} , 
 	{ "Name" : "sext_ln50", "interface" : "wire", "bitwidth" : 32, "direction" : "READONLY"} , 
 	{ "Name" : "embedding_table", "interface" : "wire", "bitwidth" : 64, "direction" : "READONLY"} , 
 	{ "Name" : "gmem_weight", "interface" : "axi_master", "bitwidth" : 16, "direction" : "READONLY", "bitSlice":[ {"cElement": [{"cName": "embedding_table","offset": { "type": "dynamic","port_name": "embedding_table","bundle": "control"},"direction": "READONLY"}]}]} , 
 	{ "Name" : "trunc_ln58_2", "interface" : "wire", "bitwidth" : 2, "direction" : "READONLY"} , 
 	{ "Name" : "gmem_io", "interface" : "axi_master", "bitwidth" : 32, "direction" : "WRITEONLY", "bitSlice":[ {"cElement": [{"cName": "input_ids","offset": { "type": "dynamic","port_name": "input_ids","bundle": "control"},"direction": "READONLY"},{"cName": "output_r","offset": { "type": "dynamic","port_name": "output_r"},"direction": "WRITEONLY"}]}]} , 
 	{ "Name" : "phi_mul", "interface" : "wire", "bitwidth" : 63, "direction" : "READONLY"} , 
 	{ "Name" : "output_r", "interface" : "wire", "bitwidth" : 64, "direction" : "READONLY"} , 
 	{ "Name" : "valid_token", "interface" : "wire", "bitwidth" : 1, "direction" : "READONLY"} ]}
# RTL Port declarations: 
set portNum 103
set portList { 
	{ ap_clk sc_in sc_logic 1 clock -1 } 
	{ ap_rst sc_in sc_logic 1 reset -1 active_high_sync } 
	{ ap_start sc_in sc_logic 1 start -1 } 
	{ ap_done sc_out sc_logic 1 predone -1 } 
	{ ap_idle sc_out sc_logic 1 done -1 } 
	{ ap_ready sc_out sc_logic 1 ready -1 } 
	{ m_axi_gmem_weight_AWVALID sc_out sc_logic 1 signal 3 } 
	{ m_axi_gmem_weight_AWREADY sc_in sc_logic 1 signal 3 } 
	{ m_axi_gmem_weight_AWADDR sc_out sc_lv 64 signal 3 } 
	{ m_axi_gmem_weight_AWID sc_out sc_lv 1 signal 3 } 
	{ m_axi_gmem_weight_AWLEN sc_out sc_lv 32 signal 3 } 
	{ m_axi_gmem_weight_AWSIZE sc_out sc_lv 3 signal 3 } 
	{ m_axi_gmem_weight_AWBURST sc_out sc_lv 2 signal 3 } 
	{ m_axi_gmem_weight_AWLOCK sc_out sc_lv 2 signal 3 } 
	{ m_axi_gmem_weight_AWCACHE sc_out sc_lv 4 signal 3 } 
	{ m_axi_gmem_weight_AWPROT sc_out sc_lv 3 signal 3 } 
	{ m_axi_gmem_weight_AWQOS sc_out sc_lv 4 signal 3 } 
	{ m_axi_gmem_weight_AWREGION sc_out sc_lv 4 signal 3 } 
	{ m_axi_gmem_weight_AWUSER sc_out sc_lv 1 signal 3 } 
	{ m_axi_gmem_weight_WVALID sc_out sc_logic 1 signal 3 } 
	{ m_axi_gmem_weight_WREADY sc_in sc_logic 1 signal 3 } 
	{ m_axi_gmem_weight_WDATA sc_out sc_lv 16 signal 3 } 
	{ m_axi_gmem_weight_WSTRB sc_out sc_lv 2 signal 3 } 
	{ m_axi_gmem_weight_WLAST sc_out sc_logic 1 signal 3 } 
	{ m_axi_gmem_weight_WID sc_out sc_lv 1 signal 3 } 
	{ m_axi_gmem_weight_WUSER sc_out sc_lv 1 signal 3 } 
	{ m_axi_gmem_weight_ARVALID sc_out sc_logic 1 signal 3 } 
	{ m_axi_gmem_weight_ARREADY sc_in sc_logic 1 signal 3 } 
	{ m_axi_gmem_weight_ARADDR sc_out sc_lv 64 signal 3 } 
	{ m_axi_gmem_weight_ARID sc_out sc_lv 1 signal 3 } 
	{ m_axi_gmem_weight_ARLEN sc_out sc_lv 32 signal 3 } 
	{ m_axi_gmem_weight_ARSIZE sc_out sc_lv 3 signal 3 } 
	{ m_axi_gmem_weight_ARBURST sc_out sc_lv 2 signal 3 } 
	{ m_axi_gmem_weight_ARLOCK sc_out sc_lv 2 signal 3 } 
	{ m_axi_gmem_weight_ARCACHE sc_out sc_lv 4 signal 3 } 
	{ m_axi_gmem_weight_ARPROT sc_out sc_lv 3 signal 3 } 
	{ m_axi_gmem_weight_ARQOS sc_out sc_lv 4 signal 3 } 
	{ m_axi_gmem_weight_ARREGION sc_out sc_lv 4 signal 3 } 
	{ m_axi_gmem_weight_ARUSER sc_out sc_lv 1 signal 3 } 
	{ m_axi_gmem_weight_RVALID sc_in sc_logic 1 signal 3 } 
	{ m_axi_gmem_weight_RREADY sc_out sc_logic 1 signal 3 } 
	{ m_axi_gmem_weight_RDATA sc_in sc_lv 16 signal 3 } 
	{ m_axi_gmem_weight_RLAST sc_in sc_logic 1 signal 3 } 
	{ m_axi_gmem_weight_RID sc_in sc_lv 1 signal 3 } 
	{ m_axi_gmem_weight_RUSER sc_in sc_lv 1 signal 3 } 
	{ m_axi_gmem_weight_RRESP sc_in sc_lv 2 signal 3 } 
	{ m_axi_gmem_weight_BVALID sc_in sc_logic 1 signal 3 } 
	{ m_axi_gmem_weight_BREADY sc_out sc_logic 1 signal 3 } 
	{ m_axi_gmem_weight_BRESP sc_in sc_lv 2 signal 3 } 
	{ m_axi_gmem_weight_BID sc_in sc_lv 1 signal 3 } 
	{ m_axi_gmem_weight_BUSER sc_in sc_lv 1 signal 3 } 
	{ m_axi_gmem_io_AWVALID sc_out sc_logic 1 signal 5 } 
	{ m_axi_gmem_io_AWREADY sc_in sc_logic 1 signal 5 } 
	{ m_axi_gmem_io_AWADDR sc_out sc_lv 64 signal 5 } 
	{ m_axi_gmem_io_AWID sc_out sc_lv 1 signal 5 } 
	{ m_axi_gmem_io_AWLEN sc_out sc_lv 32 signal 5 } 
	{ m_axi_gmem_io_AWSIZE sc_out sc_lv 3 signal 5 } 
	{ m_axi_gmem_io_AWBURST sc_out sc_lv 2 signal 5 } 
	{ m_axi_gmem_io_AWLOCK sc_out sc_lv 2 signal 5 } 
	{ m_axi_gmem_io_AWCACHE sc_out sc_lv 4 signal 5 } 
	{ m_axi_gmem_io_AWPROT sc_out sc_lv 3 signal 5 } 
	{ m_axi_gmem_io_AWQOS sc_out sc_lv 4 signal 5 } 
	{ m_axi_gmem_io_AWREGION sc_out sc_lv 4 signal 5 } 
	{ m_axi_gmem_io_AWUSER sc_out sc_lv 1 signal 5 } 
	{ m_axi_gmem_io_WVALID sc_out sc_logic 1 signal 5 } 
	{ m_axi_gmem_io_WREADY sc_in sc_logic 1 signal 5 } 
	{ m_axi_gmem_io_WDATA sc_out sc_lv 32 signal 5 } 
	{ m_axi_gmem_io_WSTRB sc_out sc_lv 4 signal 5 } 
	{ m_axi_gmem_io_WLAST sc_out sc_logic 1 signal 5 } 
	{ m_axi_gmem_io_WID sc_out sc_lv 1 signal 5 } 
	{ m_axi_gmem_io_WUSER sc_out sc_lv 1 signal 5 } 
	{ m_axi_gmem_io_ARVALID sc_out sc_logic 1 signal 5 } 
	{ m_axi_gmem_io_ARREADY sc_in sc_logic 1 signal 5 } 
	{ m_axi_gmem_io_ARADDR sc_out sc_lv 64 signal 5 } 
	{ m_axi_gmem_io_ARID sc_out sc_lv 1 signal 5 } 
	{ m_axi_gmem_io_ARLEN sc_out sc_lv 32 signal 5 } 
	{ m_axi_gmem_io_ARSIZE sc_out sc_lv 3 signal 5 } 
	{ m_axi_gmem_io_ARBURST sc_out sc_lv 2 signal 5 } 
	{ m_axi_gmem_io_ARLOCK sc_out sc_lv 2 signal 5 } 
	{ m_axi_gmem_io_ARCACHE sc_out sc_lv 4 signal 5 } 
	{ m_axi_gmem_io_ARPROT sc_out sc_lv 3 signal 5 } 
	{ m_axi_gmem_io_ARQOS sc_out sc_lv 4 signal 5 } 
	{ m_axi_gmem_io_ARREGION sc_out sc_lv 4 signal 5 } 
	{ m_axi_gmem_io_ARUSER sc_out sc_lv 1 signal 5 } 
	{ m_axi_gmem_io_RVALID sc_in sc_logic 1 signal 5 } 
	{ m_axi_gmem_io_RREADY sc_out sc_logic 1 signal 5 } 
	{ m_axi_gmem_io_RDATA sc_in sc_lv 32 signal 5 } 
	{ m_axi_gmem_io_RLAST sc_in sc_logic 1 signal 5 } 
	{ m_axi_gmem_io_RID sc_in sc_lv 1 signal 5 } 
	{ m_axi_gmem_io_RUSER sc_in sc_lv 1 signal 5 } 
	{ m_axi_gmem_io_RRESP sc_in sc_lv 2 signal 5 } 
	{ m_axi_gmem_io_BVALID sc_in sc_logic 1 signal 5 } 
	{ m_axi_gmem_io_BREADY sc_out sc_logic 1 signal 5 } 
	{ m_axi_gmem_io_BRESP sc_in sc_lv 2 signal 5 } 
	{ m_axi_gmem_io_BID sc_in sc_lv 1 signal 5 } 
	{ m_axi_gmem_io_BUSER sc_in sc_lv 1 signal 5 } 
	{ cols sc_in sc_lv 32 signal 0 } 
	{ sext_ln50 sc_in sc_lv 32 signal 1 } 
	{ embedding_table sc_in sc_lv 64 signal 2 } 
	{ trunc_ln58_2 sc_in sc_lv 2 signal 4 } 
	{ phi_mul sc_in sc_lv 63 signal 6 } 
	{ output_r sc_in sc_lv 64 signal 7 } 
	{ valid_token sc_in sc_lv 1 signal 8 } 
}
set NewPortList {[ 
	{ "name": "ap_clk", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "clock", "bundle":{"name": "ap_clk", "role": "default" }} , 
 	{ "name": "ap_rst", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "reset", "bundle":{"name": "ap_rst", "role": "default" }} , 
 	{ "name": "ap_start", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "start", "bundle":{"name": "ap_start", "role": "default" }} , 
 	{ "name": "ap_done", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "predone", "bundle":{"name": "ap_done", "role": "default" }} , 
 	{ "name": "ap_idle", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "done", "bundle":{"name": "ap_idle", "role": "default" }} , 
 	{ "name": "ap_ready", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "ready", "bundle":{"name": "ap_ready", "role": "default" }} , 
 	{ "name": "m_axi_gmem_weight_AWVALID", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "AWVALID" }} , 
 	{ "name": "m_axi_gmem_weight_AWREADY", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "AWREADY" }} , 
 	{ "name": "m_axi_gmem_weight_AWADDR", "direction": "out", "datatype": "sc_lv", "bitwidth":64, "type": "signal", "bundle":{"name": "gmem_weight", "role": "AWADDR" }} , 
 	{ "name": "m_axi_gmem_weight_AWID", "direction": "out", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "AWID" }} , 
 	{ "name": "m_axi_gmem_weight_AWLEN", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "gmem_weight", "role": "AWLEN" }} , 
 	{ "name": "m_axi_gmem_weight_AWSIZE", "direction": "out", "datatype": "sc_lv", "bitwidth":3, "type": "signal", "bundle":{"name": "gmem_weight", "role": "AWSIZE" }} , 
 	{ "name": "m_axi_gmem_weight_AWBURST", "direction": "out", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "gmem_weight", "role": "AWBURST" }} , 
 	{ "name": "m_axi_gmem_weight_AWLOCK", "direction": "out", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "gmem_weight", "role": "AWLOCK" }} , 
 	{ "name": "m_axi_gmem_weight_AWCACHE", "direction": "out", "datatype": "sc_lv", "bitwidth":4, "type": "signal", "bundle":{"name": "gmem_weight", "role": "AWCACHE" }} , 
 	{ "name": "m_axi_gmem_weight_AWPROT", "direction": "out", "datatype": "sc_lv", "bitwidth":3, "type": "signal", "bundle":{"name": "gmem_weight", "role": "AWPROT" }} , 
 	{ "name": "m_axi_gmem_weight_AWQOS", "direction": "out", "datatype": "sc_lv", "bitwidth":4, "type": "signal", "bundle":{"name": "gmem_weight", "role": "AWQOS" }} , 
 	{ "name": "m_axi_gmem_weight_AWREGION", "direction": "out", "datatype": "sc_lv", "bitwidth":4, "type": "signal", "bundle":{"name": "gmem_weight", "role": "AWREGION" }} , 
 	{ "name": "m_axi_gmem_weight_AWUSER", "direction": "out", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "AWUSER" }} , 
 	{ "name": "m_axi_gmem_weight_WVALID", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "WVALID" }} , 
 	{ "name": "m_axi_gmem_weight_WREADY", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "WREADY" }} , 
 	{ "name": "m_axi_gmem_weight_WDATA", "direction": "out", "datatype": "sc_lv", "bitwidth":16, "type": "signal", "bundle":{"name": "gmem_weight", "role": "WDATA" }} , 
 	{ "name": "m_axi_gmem_weight_WSTRB", "direction": "out", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "gmem_weight", "role": "WSTRB" }} , 
 	{ "name": "m_axi_gmem_weight_WLAST", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "WLAST" }} , 
 	{ "name": "m_axi_gmem_weight_WID", "direction": "out", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "WID" }} , 
 	{ "name": "m_axi_gmem_weight_WUSER", "direction": "out", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "WUSER" }} , 
 	{ "name": "m_axi_gmem_weight_ARVALID", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "ARVALID" }} , 
 	{ "name": "m_axi_gmem_weight_ARREADY", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "ARREADY" }} , 
 	{ "name": "m_axi_gmem_weight_ARADDR", "direction": "out", "datatype": "sc_lv", "bitwidth":64, "type": "signal", "bundle":{"name": "gmem_weight", "role": "ARADDR" }} , 
 	{ "name": "m_axi_gmem_weight_ARID", "direction": "out", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "ARID" }} , 
 	{ "name": "m_axi_gmem_weight_ARLEN", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "gmem_weight", "role": "ARLEN" }} , 
 	{ "name": "m_axi_gmem_weight_ARSIZE", "direction": "out", "datatype": "sc_lv", "bitwidth":3, "type": "signal", "bundle":{"name": "gmem_weight", "role": "ARSIZE" }} , 
 	{ "name": "m_axi_gmem_weight_ARBURST", "direction": "out", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "gmem_weight", "role": "ARBURST" }} , 
 	{ "name": "m_axi_gmem_weight_ARLOCK", "direction": "out", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "gmem_weight", "role": "ARLOCK" }} , 
 	{ "name": "m_axi_gmem_weight_ARCACHE", "direction": "out", "datatype": "sc_lv", "bitwidth":4, "type": "signal", "bundle":{"name": "gmem_weight", "role": "ARCACHE" }} , 
 	{ "name": "m_axi_gmem_weight_ARPROT", "direction": "out", "datatype": "sc_lv", "bitwidth":3, "type": "signal", "bundle":{"name": "gmem_weight", "role": "ARPROT" }} , 
 	{ "name": "m_axi_gmem_weight_ARQOS", "direction": "out", "datatype": "sc_lv", "bitwidth":4, "type": "signal", "bundle":{"name": "gmem_weight", "role": "ARQOS" }} , 
 	{ "name": "m_axi_gmem_weight_ARREGION", "direction": "out", "datatype": "sc_lv", "bitwidth":4, "type": "signal", "bundle":{"name": "gmem_weight", "role": "ARREGION" }} , 
 	{ "name": "m_axi_gmem_weight_ARUSER", "direction": "out", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "ARUSER" }} , 
 	{ "name": "m_axi_gmem_weight_RVALID", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "RVALID" }} , 
 	{ "name": "m_axi_gmem_weight_RREADY", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "RREADY" }} , 
 	{ "name": "m_axi_gmem_weight_RDATA", "direction": "in", "datatype": "sc_lv", "bitwidth":16, "type": "signal", "bundle":{"name": "gmem_weight", "role": "RDATA" }} , 
 	{ "name": "m_axi_gmem_weight_RLAST", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "RLAST" }} , 
 	{ "name": "m_axi_gmem_weight_RID", "direction": "in", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "RID" }} , 
 	{ "name": "m_axi_gmem_weight_RUSER", "direction": "in", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "RUSER" }} , 
 	{ "name": "m_axi_gmem_weight_RRESP", "direction": "in", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "gmem_weight", "role": "RRESP" }} , 
 	{ "name": "m_axi_gmem_weight_BVALID", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "BVALID" }} , 
 	{ "name": "m_axi_gmem_weight_BREADY", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "BREADY" }} , 
 	{ "name": "m_axi_gmem_weight_BRESP", "direction": "in", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "gmem_weight", "role": "BRESP" }} , 
 	{ "name": "m_axi_gmem_weight_BID", "direction": "in", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "BID" }} , 
 	{ "name": "m_axi_gmem_weight_BUSER", "direction": "in", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "BUSER" }} , 
 	{ "name": "m_axi_gmem_io_AWVALID", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "AWVALID" }} , 
 	{ "name": "m_axi_gmem_io_AWREADY", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "AWREADY" }} , 
 	{ "name": "m_axi_gmem_io_AWADDR", "direction": "out", "datatype": "sc_lv", "bitwidth":64, "type": "signal", "bundle":{"name": "gmem_io", "role": "AWADDR" }} , 
 	{ "name": "m_axi_gmem_io_AWID", "direction": "out", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "AWID" }} , 
 	{ "name": "m_axi_gmem_io_AWLEN", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "gmem_io", "role": "AWLEN" }} , 
 	{ "name": "m_axi_gmem_io_AWSIZE", "direction": "out", "datatype": "sc_lv", "bitwidth":3, "type": "signal", "bundle":{"name": "gmem_io", "role": "AWSIZE" }} , 
 	{ "name": "m_axi_gmem_io_AWBURST", "direction": "out", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "gmem_io", "role": "AWBURST" }} , 
 	{ "name": "m_axi_gmem_io_AWLOCK", "direction": "out", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "gmem_io", "role": "AWLOCK" }} , 
 	{ "name": "m_axi_gmem_io_AWCACHE", "direction": "out", "datatype": "sc_lv", "bitwidth":4, "type": "signal", "bundle":{"name": "gmem_io", "role": "AWCACHE" }} , 
 	{ "name": "m_axi_gmem_io_AWPROT", "direction": "out", "datatype": "sc_lv", "bitwidth":3, "type": "signal", "bundle":{"name": "gmem_io", "role": "AWPROT" }} , 
 	{ "name": "m_axi_gmem_io_AWQOS", "direction": "out", "datatype": "sc_lv", "bitwidth":4, "type": "signal", "bundle":{"name": "gmem_io", "role": "AWQOS" }} , 
 	{ "name": "m_axi_gmem_io_AWREGION", "direction": "out", "datatype": "sc_lv", "bitwidth":4, "type": "signal", "bundle":{"name": "gmem_io", "role": "AWREGION" }} , 
 	{ "name": "m_axi_gmem_io_AWUSER", "direction": "out", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "AWUSER" }} , 
 	{ "name": "m_axi_gmem_io_WVALID", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "WVALID" }} , 
 	{ "name": "m_axi_gmem_io_WREADY", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "WREADY" }} , 
 	{ "name": "m_axi_gmem_io_WDATA", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "gmem_io", "role": "WDATA" }} , 
 	{ "name": "m_axi_gmem_io_WSTRB", "direction": "out", "datatype": "sc_lv", "bitwidth":4, "type": "signal", "bundle":{"name": "gmem_io", "role": "WSTRB" }} , 
 	{ "name": "m_axi_gmem_io_WLAST", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "WLAST" }} , 
 	{ "name": "m_axi_gmem_io_WID", "direction": "out", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "WID" }} , 
 	{ "name": "m_axi_gmem_io_WUSER", "direction": "out", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "WUSER" }} , 
 	{ "name": "m_axi_gmem_io_ARVALID", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "ARVALID" }} , 
 	{ "name": "m_axi_gmem_io_ARREADY", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "ARREADY" }} , 
 	{ "name": "m_axi_gmem_io_ARADDR", "direction": "out", "datatype": "sc_lv", "bitwidth":64, "type": "signal", "bundle":{"name": "gmem_io", "role": "ARADDR" }} , 
 	{ "name": "m_axi_gmem_io_ARID", "direction": "out", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "ARID" }} , 
 	{ "name": "m_axi_gmem_io_ARLEN", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "gmem_io", "role": "ARLEN" }} , 
 	{ "name": "m_axi_gmem_io_ARSIZE", "direction": "out", "datatype": "sc_lv", "bitwidth":3, "type": "signal", "bundle":{"name": "gmem_io", "role": "ARSIZE" }} , 
 	{ "name": "m_axi_gmem_io_ARBURST", "direction": "out", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "gmem_io", "role": "ARBURST" }} , 
 	{ "name": "m_axi_gmem_io_ARLOCK", "direction": "out", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "gmem_io", "role": "ARLOCK" }} , 
 	{ "name": "m_axi_gmem_io_ARCACHE", "direction": "out", "datatype": "sc_lv", "bitwidth":4, "type": "signal", "bundle":{"name": "gmem_io", "role": "ARCACHE" }} , 
 	{ "name": "m_axi_gmem_io_ARPROT", "direction": "out", "datatype": "sc_lv", "bitwidth":3, "type": "signal", "bundle":{"name": "gmem_io", "role": "ARPROT" }} , 
 	{ "name": "m_axi_gmem_io_ARQOS", "direction": "out", "datatype": "sc_lv", "bitwidth":4, "type": "signal", "bundle":{"name": "gmem_io", "role": "ARQOS" }} , 
 	{ "name": "m_axi_gmem_io_ARREGION", "direction": "out", "datatype": "sc_lv", "bitwidth":4, "type": "signal", "bundle":{"name": "gmem_io", "role": "ARREGION" }} , 
 	{ "name": "m_axi_gmem_io_ARUSER", "direction": "out", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "ARUSER" }} , 
 	{ "name": "m_axi_gmem_io_RVALID", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "RVALID" }} , 
 	{ "name": "m_axi_gmem_io_RREADY", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "RREADY" }} , 
 	{ "name": "m_axi_gmem_io_RDATA", "direction": "in", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "gmem_io", "role": "RDATA" }} , 
 	{ "name": "m_axi_gmem_io_RLAST", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "RLAST" }} , 
 	{ "name": "m_axi_gmem_io_RID", "direction": "in", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "RID" }} , 
 	{ "name": "m_axi_gmem_io_RUSER", "direction": "in", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "RUSER" }} , 
 	{ "name": "m_axi_gmem_io_RRESP", "direction": "in", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "gmem_io", "role": "RRESP" }} , 
 	{ "name": "m_axi_gmem_io_BVALID", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "BVALID" }} , 
 	{ "name": "m_axi_gmem_io_BREADY", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "BREADY" }} , 
 	{ "name": "m_axi_gmem_io_BRESP", "direction": "in", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "gmem_io", "role": "BRESP" }} , 
 	{ "name": "m_axi_gmem_io_BID", "direction": "in", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "BID" }} , 
 	{ "name": "m_axi_gmem_io_BUSER", "direction": "in", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "BUSER" }} , 
 	{ "name": "cols", "direction": "in", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "cols", "role": "default" }} , 
 	{ "name": "sext_ln50", "direction": "in", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "sext_ln50", "role": "default" }} , 
 	{ "name": "embedding_table", "direction": "in", "datatype": "sc_lv", "bitwidth":64, "type": "signal", "bundle":{"name": "embedding_table", "role": "default" }} , 
 	{ "name": "trunc_ln58_2", "direction": "in", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "trunc_ln58_2", "role": "default" }} , 
 	{ "name": "phi_mul", "direction": "in", "datatype": "sc_lv", "bitwidth":63, "type": "signal", "bundle":{"name": "phi_mul", "role": "default" }} , 
 	{ "name": "output_r", "direction": "in", "datatype": "sc_lv", "bitwidth":64, "type": "signal", "bundle":{"name": "output_r", "role": "default" }} , 
 	{ "name": "valid_token", "direction": "in", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "valid_token", "role": "default" }}  ]}

set RtlHierarchyInfo {[
	{"ID" : "0", "Level" : "0", "Path" : "`AUTOTB_DUT_INST", "Parent" : "", "Child" : ["1"],
		"CDFG" : "token_embedding_Pipeline_hidden_loop",
		"Protocol" : "ap_ctrl_hs",
		"ControlExist" : "1", "ap_start" : "1", "ap_ready" : "1", "ap_done" : "1", "ap_continue" : "0", "ap_idle" : "1", "real_start" : "0",
		"Pipeline" : "None", "UnalignedPipeline" : "0", "RewindPipeline" : "0", "ProcessNetwork" : "0",
		"II" : "0",
		"VariableLatency" : "1", "ExactLatency" : "-1", "EstimateLatencyMin" : "17", "EstimateLatencyMax" : "912",
		"Combinational" : "0",
		"Datapath" : "0",
		"ClockEnable" : "0",
		"HasSubDataflow" : "0",
		"InDataflowNetwork" : "0",
		"HasNonBlockingOperation" : "0",
		"Port" : [
			{"Name" : "cols", "Type" : "None", "Direction" : "I"},
			{"Name" : "sext_ln50", "Type" : "None", "Direction" : "I"},
			{"Name" : "embedding_table", "Type" : "None", "Direction" : "I"},
			{"Name" : "gmem_weight", "Type" : "MAXI", "Direction" : "I",
				"BlockSignal" : [
					{"Name" : "gmem_weight_blk_n_AR", "Type" : "RtlSignal"},
					{"Name" : "gmem_weight_blk_n_R", "Type" : "RtlSignal"}]},
			{"Name" : "trunc_ln58_2", "Type" : "None", "Direction" : "I"},
			{"Name" : "gmem_io", "Type" : "MAXI", "Direction" : "O",
				"BlockSignal" : [
					{"Name" : "gmem_io_blk_n_AW", "Type" : "RtlSignal"},
					{"Name" : "gmem_io_blk_n_W", "Type" : "RtlSignal"},
					{"Name" : "gmem_io_blk_n_B", "Type" : "RtlSignal"}]},
			{"Name" : "phi_mul", "Type" : "None", "Direction" : "I"},
			{"Name" : "output_r", "Type" : "None", "Direction" : "I"},
			{"Name" : "valid_token", "Type" : "None", "Direction" : "I"}],
		"Loop" : [
			{"Name" : "hidden_loop", "PipelineType" : "UPC",
				"LoopDec" : {"FSMBitwidth" : "1", "FirstState" : "ap_ST_fsm_pp0_stage0", "FirstStateIter" : "ap_enable_reg_pp0_iter0", "FirstStateBlock" : "ap_block_pp0_stage0_subdone", "LastState" : "ap_ST_fsm_pp0_stage0", "LastStateIter" : "ap_enable_reg_pp0_iter15", "LastStateBlock" : "ap_block_pp0_stage0_subdone", "QuitState" : "ap_ST_fsm_pp0_stage0", "QuitStateIter" : "ap_enable_reg_pp0_iter15", "QuitStateBlock" : "ap_block_pp0_stage0_subdone", "OneDepthLoop" : "0", "has_ap_ctrl" : "1", "has_continue" : "0"}}]},
	{"ID" : "1", "Level" : "1", "Path" : "`AUTOTB_DUT_INST.flow_control_loop_pipe_sequential_init_U", "Parent" : "0"}]}


set ArgLastReadFirstWriteLatency {
	token_embedding_Pipeline_hidden_loop {
		cols {Type I LastRead 0 FirstWrite -1}
		sext_ln50 {Type I LastRead 0 FirstWrite -1}
		embedding_table {Type I LastRead 0 FirstWrite -1}
		gmem_weight {Type I LastRead 8 FirstWrite -1}
		trunc_ln58_2 {Type I LastRead 0 FirstWrite -1}
		gmem_io {Type O LastRead 12 FirstWrite 10}
		phi_mul {Type I LastRead 0 FirstWrite -1}
		output_r {Type I LastRead 0 FirstWrite -1}
		valid_token {Type I LastRead 0 FirstWrite -1}}}

set hasDtUnsupportedChannel 0

set PerformanceInfo {[
	{"Name" : "Latency", "Min" : "17", "Max" : "912"}
	, {"Name" : "Interval", "Min" : "17", "Max" : "912"}
]}

set PipelineEnableSignalInfo {[
	{"Pipeline" : "0", "EnableSignal" : "ap_enable_pp0"}
]}

set Spec2ImplPortList { 
	cols { ap_none {  { cols in_data 0 32 } } }
	sext_ln50 { ap_none {  { sext_ln50 in_data 0 32 } } }
	embedding_table { ap_none {  { embedding_table in_data 0 64 } } }
	gmem_weight { m_axi {  { m_axi_gmem_weight_AWVALID VALID 1 1 }  { m_axi_gmem_weight_AWREADY READY 0 1 }  { m_axi_gmem_weight_AWADDR ADDR 1 64 }  { m_axi_gmem_weight_AWID ID 1 1 }  { m_axi_gmem_weight_AWLEN LEN 1 32 }  { m_axi_gmem_weight_AWSIZE SIZE 1 3 }  { m_axi_gmem_weight_AWBURST BURST 1 2 }  { m_axi_gmem_weight_AWLOCK LOCK 1 2 }  { m_axi_gmem_weight_AWCACHE CACHE 1 4 }  { m_axi_gmem_weight_AWPROT PROT 1 3 }  { m_axi_gmem_weight_AWQOS QOS 1 4 }  { m_axi_gmem_weight_AWREGION REGION 1 4 }  { m_axi_gmem_weight_AWUSER USER 1 1 }  { m_axi_gmem_weight_WVALID VALID 1 1 }  { m_axi_gmem_weight_WREADY READY 0 1 }  { m_axi_gmem_weight_WDATA DATA 1 16 }  { m_axi_gmem_weight_WSTRB STRB 1 2 }  { m_axi_gmem_weight_WLAST LAST 1 1 }  { m_axi_gmem_weight_WID ID 1 1 }  { m_axi_gmem_weight_WUSER USER 1 1 }  { m_axi_gmem_weight_ARVALID VALID 1 1 }  { m_axi_gmem_weight_ARREADY READY 0 1 }  { m_axi_gmem_weight_ARADDR ADDR 1 64 }  { m_axi_gmem_weight_ARID ID 1 1 }  { m_axi_gmem_weight_ARLEN LEN 1 32 }  { m_axi_gmem_weight_ARSIZE SIZE 1 3 }  { m_axi_gmem_weight_ARBURST BURST 1 2 }  { m_axi_gmem_weight_ARLOCK LOCK 1 2 }  { m_axi_gmem_weight_ARCACHE CACHE 1 4 }  { m_axi_gmem_weight_ARPROT PROT 1 3 }  { m_axi_gmem_weight_ARQOS QOS 1 4 }  { m_axi_gmem_weight_ARREGION REGION 1 4 }  { m_axi_gmem_weight_ARUSER USER 1 1 }  { m_axi_gmem_weight_RVALID VALID 0 1 }  { m_axi_gmem_weight_RREADY READY 1 1 }  { m_axi_gmem_weight_RDATA DATA 0 16 }  { m_axi_gmem_weight_RLAST LAST 0 1 }  { m_axi_gmem_weight_RID ID 0 1 }  { m_axi_gmem_weight_RUSER USER 0 1 }  { m_axi_gmem_weight_RRESP RESP 0 2 }  { m_axi_gmem_weight_BVALID VALID 0 1 }  { m_axi_gmem_weight_BREADY READY 1 1 }  { m_axi_gmem_weight_BRESP RESP 0 2 }  { m_axi_gmem_weight_BID ID 0 1 }  { m_axi_gmem_weight_BUSER USER 0 1 } } }
	trunc_ln58_2 { ap_none {  { trunc_ln58_2 in_data 0 2 } } }
	gmem_io { m_axi {  { m_axi_gmem_io_AWVALID VALID 1 1 }  { m_axi_gmem_io_AWREADY READY 0 1 }  { m_axi_gmem_io_AWADDR ADDR 1 64 }  { m_axi_gmem_io_AWID ID 1 1 }  { m_axi_gmem_io_AWLEN LEN 1 32 }  { m_axi_gmem_io_AWSIZE SIZE 1 3 }  { m_axi_gmem_io_AWBURST BURST 1 2 }  { m_axi_gmem_io_AWLOCK LOCK 1 2 }  { m_axi_gmem_io_AWCACHE CACHE 1 4 }  { m_axi_gmem_io_AWPROT PROT 1 3 }  { m_axi_gmem_io_AWQOS QOS 1 4 }  { m_axi_gmem_io_AWREGION REGION 1 4 }  { m_axi_gmem_io_AWUSER USER 1 1 }  { m_axi_gmem_io_WVALID VALID 1 1 }  { m_axi_gmem_io_WREADY READY 0 1 }  { m_axi_gmem_io_WDATA DATA 1 32 }  { m_axi_gmem_io_WSTRB STRB 1 4 }  { m_axi_gmem_io_WLAST LAST 1 1 }  { m_axi_gmem_io_WID ID 1 1 }  { m_axi_gmem_io_WUSER USER 1 1 }  { m_axi_gmem_io_ARVALID VALID 1 1 }  { m_axi_gmem_io_ARREADY READY 0 1 }  { m_axi_gmem_io_ARADDR ADDR 1 64 }  { m_axi_gmem_io_ARID ID 1 1 }  { m_axi_gmem_io_ARLEN LEN 1 32 }  { m_axi_gmem_io_ARSIZE SIZE 1 3 }  { m_axi_gmem_io_ARBURST BURST 1 2 }  { m_axi_gmem_io_ARLOCK LOCK 1 2 }  { m_axi_gmem_io_ARCACHE CACHE 1 4 }  { m_axi_gmem_io_ARPROT PROT 1 3 }  { m_axi_gmem_io_ARQOS QOS 1 4 }  { m_axi_gmem_io_ARREGION REGION 1 4 }  { m_axi_gmem_io_ARUSER USER 1 1 }  { m_axi_gmem_io_RVALID VALID 0 1 }  { m_axi_gmem_io_RREADY READY 1 1 }  { m_axi_gmem_io_RDATA DATA 0 32 }  { m_axi_gmem_io_RLAST LAST 0 1 }  { m_axi_gmem_io_RID ID 0 1 }  { m_axi_gmem_io_RUSER USER 0 1 }  { m_axi_gmem_io_RRESP RESP 0 2 }  { m_axi_gmem_io_BVALID VALID 0 1 }  { m_axi_gmem_io_BREADY READY 1 1 }  { m_axi_gmem_io_BRESP RESP 0 2 }  { m_axi_gmem_io_BID ID 0 1 }  { m_axi_gmem_io_BUSER USER 0 1 } } }
	phi_mul { ap_none {  { phi_mul in_data 0 63 } } }
	output_r { ap_none {  { output_r in_data 0 64 } } }
	valid_token { ap_none {  { valid_token in_data 0 1 } } }
}
