open_project m10u
set_top attention_output_projection
add_files attention_output_kernel.cpp -cflags "-I."
add_files -tb attention_output_tb.cpp -cflags "-I."
open_solution f -flow_target vivado -reset
set_part {xczu9eg-ffvb1156-2-i}
create_clock -period 10 -name default
config_interface -m_axi_max_widen_bitwidth 64
set bin_dir [file normalize "../out"]
csim_design -argv $bin_dir
csynth_design
exit
