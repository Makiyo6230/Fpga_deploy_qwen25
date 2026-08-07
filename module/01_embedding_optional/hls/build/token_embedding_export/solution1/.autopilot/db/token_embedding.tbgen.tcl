set moduleName token_embedding
set isTopModule 1
set isCombinational 0
set isDatapathOnly 0
set isPipelined 0
set pipeline_type none
set FunctionProtocol ap_ctrl_hs
set isOneStateSeq 0
set ProfileFlag 0
set StallSigGenFlag 0
set isEnableWaveformDebug 1
set C_modelName {token_embedding}
set C_modelType { void 0 }
set C_modelArgList {
	{ gmem_io int 32 regular {axi_master 2}  }
	{ gmem_weight int 16 regular {axi_master 0}  }
	{ input_ids int 64 regular {axi_slave 0}  }
	{ embedding_table int 64 regular {axi_slave 0}  }
	{ output_r int 64 regular {axi_slave 0}  }
	{ token_count int 32 regular {axi_slave 0}  }
	{ hidden_size int 32 regular {axi_slave 0}  }
	{ vocab_size int 32 regular {axi_slave 0}  }
	{ status int 32 regular {axi_slave 1}  }
}
set C_modelArgMapList {[ 
	{ "Name" : "gmem_io", "interface" : "axi_master", "bitwidth" : 32, "direction" : "READWRITE", "bitSlice":[ {"cElement": [{"cName": "input_ids","offset": { "type": "dynamic","port_name": "input_ids","bundle": "control"},"direction": "READONLY"},{"cName": "output_r","offset": { "type": "dynamic","port_name": "output_r"},"direction": "WRITEONLY"}]}]} , 
 	{ "Name" : "gmem_weight", "interface" : "axi_master", "bitwidth" : 16, "direction" : "READONLY", "bitSlice":[ {"cElement": [{"cName": "embedding_table","offset": { "type": "dynamic","port_name": "embedding_table","bundle": "control"},"direction": "READONLY"}]}]} , 
 	{ "Name" : "input_ids", "interface" : "axi_slave", "bundle":"control","type":"ap_none","bitwidth" : 64, "direction" : "READONLY", "offset" : {"in":16}, "offset_end" : {"in":27}} , 
 	{ "Name" : "embedding_table", "interface" : "axi_slave", "bundle":"control","type":"ap_none","bitwidth" : 64, "direction" : "READONLY", "offset" : {"in":28}, "offset_end" : {"in":39}} , 
 	{ "Name" : "output_r", "interface" : "axi_slave", "bundle":"control","type":"ap_none","bitwidth" : 64, "direction" : "READONLY", "offset" : {"in":40}, "offset_end" : {"in":51}} , 
 	{ "Name" : "token_count", "interface" : "axi_slave", "bundle":"control","type":"ap_none","bitwidth" : 32, "direction" : "READONLY", "offset" : {"in":52}, "offset_end" : {"in":59}} , 
 	{ "Name" : "hidden_size", "interface" : "axi_slave", "bundle":"control","type":"ap_none","bitwidth" : 32, "direction" : "READONLY", "offset" : {"in":60}, "offset_end" : {"in":67}} , 
 	{ "Name" : "vocab_size", "interface" : "axi_slave", "bundle":"control","type":"ap_none","bitwidth" : 32, "direction" : "READONLY", "offset" : {"in":68}, "offset_end" : {"in":75}} , 
 	{ "Name" : "status", "interface" : "axi_slave", "bundle":"control","type":"ap_vld","bitwidth" : 32, "direction" : "WRITEONLY", "offset" : {"out":76}, "offset_end" : {"out":83}} ]}
# RTL Port declarations: 
set portNum 110
set portList { 
	{ ap_clk sc_in sc_logic 1 clock -1 } 
	{ ap_rst_n sc_in sc_logic 1 reset -1 active_low_sync } 
	{ m_axi_gmem_io_AWVALID sc_out sc_logic 1 signal 0 } 
	{ m_axi_gmem_io_AWREADY sc_in sc_logic 1 signal 0 } 
	{ m_axi_gmem_io_AWADDR sc_out sc_lv 64 signal 0 } 
	{ m_axi_gmem_io_AWID sc_out sc_lv 1 signal 0 } 
	{ m_axi_gmem_io_AWLEN sc_out sc_lv 8 signal 0 } 
	{ m_axi_gmem_io_AWSIZE sc_out sc_lv 3 signal 0 } 
	{ m_axi_gmem_io_AWBURST sc_out sc_lv 2 signal 0 } 
	{ m_axi_gmem_io_AWLOCK sc_out sc_lv 2 signal 0 } 
	{ m_axi_gmem_io_AWCACHE sc_out sc_lv 4 signal 0 } 
	{ m_axi_gmem_io_AWPROT sc_out sc_lv 3 signal 0 } 
	{ m_axi_gmem_io_AWQOS sc_out sc_lv 4 signal 0 } 
	{ m_axi_gmem_io_AWREGION sc_out sc_lv 4 signal 0 } 
	{ m_axi_gmem_io_AWUSER sc_out sc_lv 1 signal 0 } 
	{ m_axi_gmem_io_WVALID sc_out sc_logic 1 signal 0 } 
	{ m_axi_gmem_io_WREADY sc_in sc_logic 1 signal 0 } 
	{ m_axi_gmem_io_WDATA sc_out sc_lv 32 signal 0 } 
	{ m_axi_gmem_io_WSTRB sc_out sc_lv 4 signal 0 } 
	{ m_axi_gmem_io_WLAST sc_out sc_logic 1 signal 0 } 
	{ m_axi_gmem_io_WID sc_out sc_lv 1 signal 0 } 
	{ m_axi_gmem_io_WUSER sc_out sc_lv 1 signal 0 } 
	{ m_axi_gmem_io_ARVALID sc_out sc_logic 1 signal 0 } 
	{ m_axi_gmem_io_ARREADY sc_in sc_logic 1 signal 0 } 
	{ m_axi_gmem_io_ARADDR sc_out sc_lv 64 signal 0 } 
	{ m_axi_gmem_io_ARID sc_out sc_lv 1 signal 0 } 
	{ m_axi_gmem_io_ARLEN sc_out sc_lv 8 signal 0 } 
	{ m_axi_gmem_io_ARSIZE sc_out sc_lv 3 signal 0 } 
	{ m_axi_gmem_io_ARBURST sc_out sc_lv 2 signal 0 } 
	{ m_axi_gmem_io_ARLOCK sc_out sc_lv 2 signal 0 } 
	{ m_axi_gmem_io_ARCACHE sc_out sc_lv 4 signal 0 } 
	{ m_axi_gmem_io_ARPROT sc_out sc_lv 3 signal 0 } 
	{ m_axi_gmem_io_ARQOS sc_out sc_lv 4 signal 0 } 
	{ m_axi_gmem_io_ARREGION sc_out sc_lv 4 signal 0 } 
	{ m_axi_gmem_io_ARUSER sc_out sc_lv 1 signal 0 } 
	{ m_axi_gmem_io_RVALID sc_in sc_logic 1 signal 0 } 
	{ m_axi_gmem_io_RREADY sc_out sc_logic 1 signal 0 } 
	{ m_axi_gmem_io_RDATA sc_in sc_lv 32 signal 0 } 
	{ m_axi_gmem_io_RLAST sc_in sc_logic 1 signal 0 } 
	{ m_axi_gmem_io_RID sc_in sc_lv 1 signal 0 } 
	{ m_axi_gmem_io_RUSER sc_in sc_lv 1 signal 0 } 
	{ m_axi_gmem_io_RRESP sc_in sc_lv 2 signal 0 } 
	{ m_axi_gmem_io_BVALID sc_in sc_logic 1 signal 0 } 
	{ m_axi_gmem_io_BREADY sc_out sc_logic 1 signal 0 } 
	{ m_axi_gmem_io_BRESP sc_in sc_lv 2 signal 0 } 
	{ m_axi_gmem_io_BID sc_in sc_lv 1 signal 0 } 
	{ m_axi_gmem_io_BUSER sc_in sc_lv 1 signal 0 } 
	{ m_axi_gmem_weight_AWVALID sc_out sc_logic 1 signal 1 } 
	{ m_axi_gmem_weight_AWREADY sc_in sc_logic 1 signal 1 } 
	{ m_axi_gmem_weight_AWADDR sc_out sc_lv 64 signal 1 } 
	{ m_axi_gmem_weight_AWID sc_out sc_lv 1 signal 1 } 
	{ m_axi_gmem_weight_AWLEN sc_out sc_lv 8 signal 1 } 
	{ m_axi_gmem_weight_AWSIZE sc_out sc_lv 3 signal 1 } 
	{ m_axi_gmem_weight_AWBURST sc_out sc_lv 2 signal 1 } 
	{ m_axi_gmem_weight_AWLOCK sc_out sc_lv 2 signal 1 } 
	{ m_axi_gmem_weight_AWCACHE sc_out sc_lv 4 signal 1 } 
	{ m_axi_gmem_weight_AWPROT sc_out sc_lv 3 signal 1 } 
	{ m_axi_gmem_weight_AWQOS sc_out sc_lv 4 signal 1 } 
	{ m_axi_gmem_weight_AWREGION sc_out sc_lv 4 signal 1 } 
	{ m_axi_gmem_weight_AWUSER sc_out sc_lv 1 signal 1 } 
	{ m_axi_gmem_weight_WVALID sc_out sc_logic 1 signal 1 } 
	{ m_axi_gmem_weight_WREADY sc_in sc_logic 1 signal 1 } 
	{ m_axi_gmem_weight_WDATA sc_out sc_lv 32 signal 1 } 
	{ m_axi_gmem_weight_WSTRB sc_out sc_lv 4 signal 1 } 
	{ m_axi_gmem_weight_WLAST sc_out sc_logic 1 signal 1 } 
	{ m_axi_gmem_weight_WID sc_out sc_lv 1 signal 1 } 
	{ m_axi_gmem_weight_WUSER sc_out sc_lv 1 signal 1 } 
	{ m_axi_gmem_weight_ARVALID sc_out sc_logic 1 signal 1 } 
	{ m_axi_gmem_weight_ARREADY sc_in sc_logic 1 signal 1 } 
	{ m_axi_gmem_weight_ARADDR sc_out sc_lv 64 signal 1 } 
	{ m_axi_gmem_weight_ARID sc_out sc_lv 1 signal 1 } 
	{ m_axi_gmem_weight_ARLEN sc_out sc_lv 8 signal 1 } 
	{ m_axi_gmem_weight_ARSIZE sc_out sc_lv 3 signal 1 } 
	{ m_axi_gmem_weight_ARBURST sc_out sc_lv 2 signal 1 } 
	{ m_axi_gmem_weight_ARLOCK sc_out sc_lv 2 signal 1 } 
	{ m_axi_gmem_weight_ARCACHE sc_out sc_lv 4 signal 1 } 
	{ m_axi_gmem_weight_ARPROT sc_out sc_lv 3 signal 1 } 
	{ m_axi_gmem_weight_ARQOS sc_out sc_lv 4 signal 1 } 
	{ m_axi_gmem_weight_ARREGION sc_out sc_lv 4 signal 1 } 
	{ m_axi_gmem_weight_ARUSER sc_out sc_lv 1 signal 1 } 
	{ m_axi_gmem_weight_RVALID sc_in sc_logic 1 signal 1 } 
	{ m_axi_gmem_weight_RREADY sc_out sc_logic 1 signal 1 } 
	{ m_axi_gmem_weight_RDATA sc_in sc_lv 32 signal 1 } 
	{ m_axi_gmem_weight_RLAST sc_in sc_logic 1 signal 1 } 
	{ m_axi_gmem_weight_RID sc_in sc_lv 1 signal 1 } 
	{ m_axi_gmem_weight_RUSER sc_in sc_lv 1 signal 1 } 
	{ m_axi_gmem_weight_RRESP sc_in sc_lv 2 signal 1 } 
	{ m_axi_gmem_weight_BVALID sc_in sc_logic 1 signal 1 } 
	{ m_axi_gmem_weight_BREADY sc_out sc_logic 1 signal 1 } 
	{ m_axi_gmem_weight_BRESP sc_in sc_lv 2 signal 1 } 
	{ m_axi_gmem_weight_BID sc_in sc_lv 1 signal 1 } 
	{ m_axi_gmem_weight_BUSER sc_in sc_lv 1 signal 1 } 
	{ s_axi_control_AWVALID sc_in sc_logic 1 signal -1 } 
	{ s_axi_control_AWREADY sc_out sc_logic 1 signal -1 } 
	{ s_axi_control_AWADDR sc_in sc_lv 7 signal -1 } 
	{ s_axi_control_WVALID sc_in sc_logic 1 signal -1 } 
	{ s_axi_control_WREADY sc_out sc_logic 1 signal -1 } 
	{ s_axi_control_WDATA sc_in sc_lv 32 signal -1 } 
	{ s_axi_control_WSTRB sc_in sc_lv 4 signal -1 } 
	{ s_axi_control_ARVALID sc_in sc_logic 1 signal -1 } 
	{ s_axi_control_ARREADY sc_out sc_logic 1 signal -1 } 
	{ s_axi_control_ARADDR sc_in sc_lv 7 signal -1 } 
	{ s_axi_control_RVALID sc_out sc_logic 1 signal -1 } 
	{ s_axi_control_RREADY sc_in sc_logic 1 signal -1 } 
	{ s_axi_control_RDATA sc_out sc_lv 32 signal -1 } 
	{ s_axi_control_RRESP sc_out sc_lv 2 signal -1 } 
	{ s_axi_control_BVALID sc_out sc_logic 1 signal -1 } 
	{ s_axi_control_BREADY sc_in sc_logic 1 signal -1 } 
	{ s_axi_control_BRESP sc_out sc_lv 2 signal -1 } 
	{ interrupt sc_out sc_logic 1 signal -1 } 
}
set NewPortList {[ 
	{ "name": "s_axi_control_AWADDR", "direction": "in", "datatype": "sc_lv", "bitwidth":7, "type": "signal", "bundle":{"name": "control", "role": "AWADDR" },"address":[{"name":"token_embedding","role":"start","value":"0","valid_bit":"0"},{"name":"token_embedding","role":"continue","value":"0","valid_bit":"4"},{"name":"token_embedding","role":"auto_start","value":"0","valid_bit":"7"},{"name":"input_ids","role":"data","value":"16"},{"name":"embedding_table","role":"data","value":"28"},{"name":"output_r","role":"data","value":"40"},{"name":"token_count","role":"data","value":"52"},{"name":"hidden_size","role":"data","value":"60"},{"name":"vocab_size","role":"data","value":"68"}] },
	{ "name": "s_axi_control_AWVALID", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "control", "role": "AWVALID" } },
	{ "name": "s_axi_control_AWREADY", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "control", "role": "AWREADY" } },
	{ "name": "s_axi_control_WVALID", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "control", "role": "WVALID" } },
	{ "name": "s_axi_control_WREADY", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "control", "role": "WREADY" } },
	{ "name": "s_axi_control_WDATA", "direction": "in", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "control", "role": "WDATA" } },
	{ "name": "s_axi_control_WSTRB", "direction": "in", "datatype": "sc_lv", "bitwidth":4, "type": "signal", "bundle":{"name": "control", "role": "WSTRB" } },
	{ "name": "s_axi_control_ARADDR", "direction": "in", "datatype": "sc_lv", "bitwidth":7, "type": "signal", "bundle":{"name": "control", "role": "ARADDR" },"address":[{"name":"token_embedding","role":"start","value":"0","valid_bit":"0"},{"name":"token_embedding","role":"done","value":"0","valid_bit":"1"},{"name":"token_embedding","role":"idle","value":"0","valid_bit":"2"},{"name":"token_embedding","role":"ready","value":"0","valid_bit":"3"},{"name":"token_embedding","role":"auto_start","value":"0","valid_bit":"7"},{"name":"status","role":"data","value":"76"}, {"name":"status","role":"valid","value":"80","valid_bit":"0"}] },
	{ "name": "s_axi_control_ARVALID", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "control", "role": "ARVALID" } },
	{ "name": "s_axi_control_ARREADY", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "control", "role": "ARREADY" } },
	{ "name": "s_axi_control_RVALID", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "control", "role": "RVALID" } },
	{ "name": "s_axi_control_RREADY", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "control", "role": "RREADY" } },
	{ "name": "s_axi_control_RDATA", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "control", "role": "RDATA" } },
	{ "name": "s_axi_control_RRESP", "direction": "out", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "control", "role": "RRESP" } },
	{ "name": "s_axi_control_BVALID", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "control", "role": "BVALID" } },
	{ "name": "s_axi_control_BREADY", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "control", "role": "BREADY" } },
	{ "name": "s_axi_control_BRESP", "direction": "out", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "control", "role": "BRESP" } },
	{ "name": "interrupt", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "control", "role": "interrupt" } }, 
 	{ "name": "ap_clk", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "clock", "bundle":{"name": "ap_clk", "role": "default" }} , 
 	{ "name": "ap_rst_n", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "reset", "bundle":{"name": "ap_rst_n", "role": "default" }} , 
 	{ "name": "m_axi_gmem_io_AWVALID", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "AWVALID" }} , 
 	{ "name": "m_axi_gmem_io_AWREADY", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "AWREADY" }} , 
 	{ "name": "m_axi_gmem_io_AWADDR", "direction": "out", "datatype": "sc_lv", "bitwidth":64, "type": "signal", "bundle":{"name": "gmem_io", "role": "AWADDR" }} , 
 	{ "name": "m_axi_gmem_io_AWID", "direction": "out", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_io", "role": "AWID" }} , 
 	{ "name": "m_axi_gmem_io_AWLEN", "direction": "out", "datatype": "sc_lv", "bitwidth":8, "type": "signal", "bundle":{"name": "gmem_io", "role": "AWLEN" }} , 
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
 	{ "name": "m_axi_gmem_io_ARLEN", "direction": "out", "datatype": "sc_lv", "bitwidth":8, "type": "signal", "bundle":{"name": "gmem_io", "role": "ARLEN" }} , 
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
 	{ "name": "m_axi_gmem_weight_AWVALID", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "AWVALID" }} , 
 	{ "name": "m_axi_gmem_weight_AWREADY", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "AWREADY" }} , 
 	{ "name": "m_axi_gmem_weight_AWADDR", "direction": "out", "datatype": "sc_lv", "bitwidth":64, "type": "signal", "bundle":{"name": "gmem_weight", "role": "AWADDR" }} , 
 	{ "name": "m_axi_gmem_weight_AWID", "direction": "out", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "AWID" }} , 
 	{ "name": "m_axi_gmem_weight_AWLEN", "direction": "out", "datatype": "sc_lv", "bitwidth":8, "type": "signal", "bundle":{"name": "gmem_weight", "role": "AWLEN" }} , 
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
 	{ "name": "m_axi_gmem_weight_WDATA", "direction": "out", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "gmem_weight", "role": "WDATA" }} , 
 	{ "name": "m_axi_gmem_weight_WSTRB", "direction": "out", "datatype": "sc_lv", "bitwidth":4, "type": "signal", "bundle":{"name": "gmem_weight", "role": "WSTRB" }} , 
 	{ "name": "m_axi_gmem_weight_WLAST", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "WLAST" }} , 
 	{ "name": "m_axi_gmem_weight_WID", "direction": "out", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "WID" }} , 
 	{ "name": "m_axi_gmem_weight_WUSER", "direction": "out", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "WUSER" }} , 
 	{ "name": "m_axi_gmem_weight_ARVALID", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "ARVALID" }} , 
 	{ "name": "m_axi_gmem_weight_ARREADY", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "ARREADY" }} , 
 	{ "name": "m_axi_gmem_weight_ARADDR", "direction": "out", "datatype": "sc_lv", "bitwidth":64, "type": "signal", "bundle":{"name": "gmem_weight", "role": "ARADDR" }} , 
 	{ "name": "m_axi_gmem_weight_ARID", "direction": "out", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "ARID" }} , 
 	{ "name": "m_axi_gmem_weight_ARLEN", "direction": "out", "datatype": "sc_lv", "bitwidth":8, "type": "signal", "bundle":{"name": "gmem_weight", "role": "ARLEN" }} , 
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
 	{ "name": "m_axi_gmem_weight_RDATA", "direction": "in", "datatype": "sc_lv", "bitwidth":32, "type": "signal", "bundle":{"name": "gmem_weight", "role": "RDATA" }} , 
 	{ "name": "m_axi_gmem_weight_RLAST", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "RLAST" }} , 
 	{ "name": "m_axi_gmem_weight_RID", "direction": "in", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "RID" }} , 
 	{ "name": "m_axi_gmem_weight_RUSER", "direction": "in", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "RUSER" }} , 
 	{ "name": "m_axi_gmem_weight_RRESP", "direction": "in", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "gmem_weight", "role": "RRESP" }} , 
 	{ "name": "m_axi_gmem_weight_BVALID", "direction": "in", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "BVALID" }} , 
 	{ "name": "m_axi_gmem_weight_BREADY", "direction": "out", "datatype": "sc_logic", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "BREADY" }} , 
 	{ "name": "m_axi_gmem_weight_BRESP", "direction": "in", "datatype": "sc_lv", "bitwidth":2, "type": "signal", "bundle":{"name": "gmem_weight", "role": "BRESP" }} , 
 	{ "name": "m_axi_gmem_weight_BID", "direction": "in", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "BID" }} , 
 	{ "name": "m_axi_gmem_weight_BUSER", "direction": "in", "datatype": "sc_lv", "bitwidth":1, "type": "signal", "bundle":{"name": "gmem_weight", "role": "BUSER" }}  ]}

set RtlHierarchyInfo {[
	{"ID" : "0", "Level" : "0", "Path" : "`AUTOTB_DUT_INST", "Parent" : "", "Child" : ["1", "3", "4", "5", "6"],
		"CDFG" : "token_embedding",
		"Protocol" : "ap_ctrl_hs",
		"ControlExist" : "1", "ap_start" : "1", "ap_ready" : "1", "ap_done" : "1", "ap_continue" : "0", "ap_idle" : "1", "real_start" : "0",
		"Pipeline" : "None", "UnalignedPipeline" : "0", "RewindPipeline" : "0", "ProcessNetwork" : "0",
		"II" : "0",
		"VariableLatency" : "1", "ExactLatency" : "-1", "EstimateLatencyMin" : "2", "EstimateLatencyMax" : "33021",
		"Combinational" : "0",
		"Datapath" : "0",
		"ClockEnable" : "0",
		"HasSubDataflow" : "0",
		"InDataflowNetwork" : "0",
		"HasNonBlockingOperation" : "0",
		"Port" : [
			{"Name" : "gmem_io", "Type" : "MAXI", "Direction" : "IO",
				"BlockSignal" : [
					{"Name" : "gmem_io_blk_n_AR", "Type" : "RtlSignal"},
					{"Name" : "gmem_io_blk_n_R", "Type" : "RtlSignal"}],
				"SubConnect" : [
					{"ID" : "1", "SubInstance" : "grp_token_embedding_Pipeline_hidden_loop_fu_194", "Port" : "gmem_io", "Inst_start_state" : "12", "Inst_end_state" : "13"}]},
			{"Name" : "gmem_weight", "Type" : "MAXI", "Direction" : "I",
				"SubConnect" : [
					{"ID" : "1", "SubInstance" : "grp_token_embedding_Pipeline_hidden_loop_fu_194", "Port" : "gmem_weight", "Inst_start_state" : "12", "Inst_end_state" : "13"}]},
			{"Name" : "input_ids", "Type" : "None", "Direction" : "I"},
			{"Name" : "embedding_table", "Type" : "None", "Direction" : "I"},
			{"Name" : "output_r", "Type" : "None", "Direction" : "I"},
			{"Name" : "token_count", "Type" : "None", "Direction" : "I"},
			{"Name" : "hidden_size", "Type" : "None", "Direction" : "I"},
			{"Name" : "vocab_size", "Type" : "None", "Direction" : "I"},
			{"Name" : "status", "Type" : "Vld", "Direction" : "O"}],
		"Loop" : [
			{"Name" : "token_loop", "PipelineType" : "no",
				"LoopDec" : {"FSMBitwidth" : "14", "FirstState" : "ap_ST_fsm_state9", "LastState" : ["ap_ST_fsm_state13"], "QuitState" : ["ap_ST_fsm_state9"], "PreState" : ["ap_ST_fsm_state8"], "PostState" : ["ap_ST_fsm_state14"], "OneDepthLoop" : "0", "OneStateBlock": ""}}]},
	{"ID" : "1", "Level" : "1", "Path" : "`AUTOTB_DUT_INST.grp_token_embedding_Pipeline_hidden_loop_fu_194", "Parent" : "0", "Child" : ["2"],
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
	{"ID" : "2", "Level" : "2", "Path" : "`AUTOTB_DUT_INST.grp_token_embedding_Pipeline_hidden_loop_fu_194.flow_control_loop_pipe_sequential_init_U", "Parent" : "1"},
	{"ID" : "3", "Level" : "1", "Path" : "`AUTOTB_DUT_INST.control_s_axi_U", "Parent" : "0"},
	{"ID" : "4", "Level" : "1", "Path" : "`AUTOTB_DUT_INST.gmem_io_m_axi_U", "Parent" : "0"},
	{"ID" : "5", "Level" : "1", "Path" : "`AUTOTB_DUT_INST.gmem_weight_m_axi_U", "Parent" : "0"},
	{"ID" : "6", "Level" : "1", "Path" : "`AUTOTB_DUT_INST.mul_32s_32s_32_1_1_U10", "Parent" : "0"}]}


set ArgLastReadFirstWriteLatency {
	token_embedding {
		gmem_io {Type IO LastRead 12 FirstWrite 10}
		gmem_weight {Type I LastRead 8 FirstWrite -1}
		input_ids {Type I LastRead 0 FirstWrite -1}
		embedding_table {Type I LastRead 0 FirstWrite -1}
		output_r {Type I LastRead 0 FirstWrite -1}
		token_count {Type I LastRead 0 FirstWrite -1}
		hidden_size {Type I LastRead 0 FirstWrite -1}
		vocab_size {Type I LastRead 0 FirstWrite -1}
		status {Type O LastRead -1 FirstWrite 9}}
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
	{"Name" : "Latency", "Min" : "2", "Max" : "33021"}
	, {"Name" : "Interval", "Min" : "3", "Max" : "33022"}
]}

set PipelineEnableSignalInfo {[
]}

set Spec2ImplPortList { 
	gmem_io { m_axi {  { m_axi_gmem_io_AWVALID VALID 1 1 }  { m_axi_gmem_io_AWREADY READY 0 1 }  { m_axi_gmem_io_AWADDR ADDR 1 64 }  { m_axi_gmem_io_AWID ID 1 1 }  { m_axi_gmem_io_AWLEN LEN 1 8 }  { m_axi_gmem_io_AWSIZE SIZE 1 3 }  { m_axi_gmem_io_AWBURST BURST 1 2 }  { m_axi_gmem_io_AWLOCK LOCK 1 2 }  { m_axi_gmem_io_AWCACHE CACHE 1 4 }  { m_axi_gmem_io_AWPROT PROT 1 3 }  { m_axi_gmem_io_AWQOS QOS 1 4 }  { m_axi_gmem_io_AWREGION REGION 1 4 }  { m_axi_gmem_io_AWUSER USER 1 1 }  { m_axi_gmem_io_WVALID VALID 1 1 }  { m_axi_gmem_io_WREADY READY 0 1 }  { m_axi_gmem_io_WDATA DATA 1 32 }  { m_axi_gmem_io_WSTRB STRB 1 4 }  { m_axi_gmem_io_WLAST LAST 1 1 }  { m_axi_gmem_io_WID ID 1 1 }  { m_axi_gmem_io_WUSER USER 1 1 }  { m_axi_gmem_io_ARVALID VALID 1 1 }  { m_axi_gmem_io_ARREADY READY 0 1 }  { m_axi_gmem_io_ARADDR ADDR 1 64 }  { m_axi_gmem_io_ARID ID 1 1 }  { m_axi_gmem_io_ARLEN LEN 1 8 }  { m_axi_gmem_io_ARSIZE SIZE 1 3 }  { m_axi_gmem_io_ARBURST BURST 1 2 }  { m_axi_gmem_io_ARLOCK LOCK 1 2 }  { m_axi_gmem_io_ARCACHE CACHE 1 4 }  { m_axi_gmem_io_ARPROT PROT 1 3 }  { m_axi_gmem_io_ARQOS QOS 1 4 }  { m_axi_gmem_io_ARREGION REGION 1 4 }  { m_axi_gmem_io_ARUSER USER 1 1 }  { m_axi_gmem_io_RVALID VALID 0 1 }  { m_axi_gmem_io_RREADY READY 1 1 }  { m_axi_gmem_io_RDATA DATA 0 32 }  { m_axi_gmem_io_RLAST LAST 0 1 }  { m_axi_gmem_io_RID ID 0 1 }  { m_axi_gmem_io_RUSER USER 0 1 }  { m_axi_gmem_io_RRESP RESP 0 2 }  { m_axi_gmem_io_BVALID VALID 0 1 }  { m_axi_gmem_io_BREADY READY 1 1 }  { m_axi_gmem_io_BRESP RESP 0 2 }  { m_axi_gmem_io_BID ID 0 1 }  { m_axi_gmem_io_BUSER USER 0 1 } } }
	gmem_weight { m_axi {  { m_axi_gmem_weight_AWVALID VALID 1 1 }  { m_axi_gmem_weight_AWREADY READY 0 1 }  { m_axi_gmem_weight_AWADDR ADDR 1 64 }  { m_axi_gmem_weight_AWID ID 1 1 }  { m_axi_gmem_weight_AWLEN LEN 1 8 }  { m_axi_gmem_weight_AWSIZE SIZE 1 3 }  { m_axi_gmem_weight_AWBURST BURST 1 2 }  { m_axi_gmem_weight_AWLOCK LOCK 1 2 }  { m_axi_gmem_weight_AWCACHE CACHE 1 4 }  { m_axi_gmem_weight_AWPROT PROT 1 3 }  { m_axi_gmem_weight_AWQOS QOS 1 4 }  { m_axi_gmem_weight_AWREGION REGION 1 4 }  { m_axi_gmem_weight_AWUSER USER 1 1 }  { m_axi_gmem_weight_WVALID VALID 1 1 }  { m_axi_gmem_weight_WREADY READY 0 1 }  { m_axi_gmem_weight_WDATA DATA 1 32 }  { m_axi_gmem_weight_WSTRB STRB 1 4 }  { m_axi_gmem_weight_WLAST LAST 1 1 }  { m_axi_gmem_weight_WID ID 1 1 }  { m_axi_gmem_weight_WUSER USER 1 1 }  { m_axi_gmem_weight_ARVALID VALID 1 1 }  { m_axi_gmem_weight_ARREADY READY 0 1 }  { m_axi_gmem_weight_ARADDR ADDR 1 64 }  { m_axi_gmem_weight_ARID ID 1 1 }  { m_axi_gmem_weight_ARLEN LEN 1 8 }  { m_axi_gmem_weight_ARSIZE SIZE 1 3 }  { m_axi_gmem_weight_ARBURST BURST 1 2 }  { m_axi_gmem_weight_ARLOCK LOCK 1 2 }  { m_axi_gmem_weight_ARCACHE CACHE 1 4 }  { m_axi_gmem_weight_ARPROT PROT 1 3 }  { m_axi_gmem_weight_ARQOS QOS 1 4 }  { m_axi_gmem_weight_ARREGION REGION 1 4 }  { m_axi_gmem_weight_ARUSER USER 1 1 }  { m_axi_gmem_weight_RVALID VALID 0 1 }  { m_axi_gmem_weight_RREADY READY 1 1 }  { m_axi_gmem_weight_RDATA DATA 0 32 }  { m_axi_gmem_weight_RLAST LAST 0 1 }  { m_axi_gmem_weight_RID ID 0 1 }  { m_axi_gmem_weight_RUSER USER 0 1 }  { m_axi_gmem_weight_RRESP RESP 0 2 }  { m_axi_gmem_weight_BVALID VALID 0 1 }  { m_axi_gmem_weight_BREADY READY 1 1 }  { m_axi_gmem_weight_BRESP RESP 0 2 }  { m_axi_gmem_weight_BID ID 0 1 }  { m_axi_gmem_weight_BUSER USER 0 1 } } }
}

set busDeadlockParameterList { 
	{ gmem_io { NUM_READ_OUTSTANDING 16 NUM_WRITE_OUTSTANDING 16 MAX_READ_BURST_LENGTH 16 MAX_WRITE_BURST_LENGTH 256 } } \
	{ gmem_weight { NUM_READ_OUTSTANDING 16 NUM_WRITE_OUTSTANDING 16 MAX_READ_BURST_LENGTH 256 MAX_WRITE_BURST_LENGTH 16 } } \
}

# RTL port scheduling information:
set fifoSchedulingInfoList { 
}

# RTL bus port read request latency information:
set busReadReqLatencyList { 
	{ gmem_io 1 }
	{ gmem_weight 1 }
}

# RTL bus port write response latency information:
set busWriteResLatencyList { 
	{ gmem_io 1 }
	{ gmem_weight 1 }
}

# RTL array port load latency information:
set memoryLoadLatencyList { 
}
