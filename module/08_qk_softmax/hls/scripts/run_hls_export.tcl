############################################################
## This file is generated automatically by Vitis HLS.
## Please DO NOT edit it.
## Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
############################################################
open_project m8_attn
set_top m8_attn_D64
add_files m8_attn/m8_attn.cpp
add_files m8_attn/m8_attn.h
add_files -tb m8_attn/m8_attn_test.cpp -cflags "-Wno-unknown-pragmas" -csimflags "-Wno-unknown-pragmas"
add_files -tb m8_attn/m8_attn_test.h -cflags "-Wno-unknown-pragmas" -csimflags "-Wno-unknown-pragmas"
open_solution "solution1" -flow_target vivado
set_part {xczu9eg-ffvb1156-2-i}
create_clock -period 10 -name default
config_export -format ip_catalog -rtl verilog
source "./m8_attn/solution1/directives.tcl"
csim_design
csynth_design
cosim_design
export_design -rtl verilog -format ip_catalog
