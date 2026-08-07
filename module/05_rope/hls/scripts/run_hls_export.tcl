############################################################
## This file is generated automatically by Vitis HLS.
## Please DO NOT edit it.
## Copyright 1986-2021 Xilinx, Inc. All Rights Reserved.
############################################################
open_project m5_rope
set_top m5_rope_D64
add_files m5_rope/m5_rope.h
add_files m5_rope/m5_rope.cpp
add_files -tb m5_rope/m5_rope_test.cpp -cflags "-Wno-unknown-pragmas" -csimflags "-Wno-unknown-pragmas"
add_files -tb m5_rope/m5_rope_test.h -cflags "-Wno-unknown-pragmas" -csimflags "-Wno-unknown-pragmas"
open_solution "solution0" -flow_target vivado
set_part {xczu9eg-ffvb1156-2-i}
create_clock -period 10 -name default
config_export -format ip_catalog -rtl verilog
source "./m5_rope/solution0/directives.tcl"
csim_design
csynth_design
cosim_design
export_design -rtl verilog -format ip_catalog
