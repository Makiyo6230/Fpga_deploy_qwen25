# Vitis HLS 2021.1 full-size QKV for the connected AXU9EGB board.

open_project m4u
set_top qkv_proj
add_files qkv_kernel.cpp -cflags "-I."
add_files -tb qkv_tb.cpp -cflags "-I."

open_solution f -flow_target vivado -reset
set_part {xczu9eg-ffvb1156-2-i}
create_clock -period 10 -name default
config_interface -m_axi_max_widen_bitwidth 64

set bin_dir [file normalize "../out"]
csim_design -argv $bin_dir
csynth_design
exit
