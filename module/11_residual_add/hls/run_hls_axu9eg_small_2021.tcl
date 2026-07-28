open_project m11u
set_top attention_residual_add
set flags [join [list \
    "-I." "-DRESIDUAL_H=16" "-DRESIDUAL_T_MAX=4" \
    "-DRESIDUAL_DEPTH=64" \
] " "]
add_files residual_add_kernel.cpp -cflags $flags
add_files -tb residual_add_tb.cpp -cflags $flags
open_solution s -flow_target vivado -reset
set_part {xczu9eg-ffvb1156-2-i}
create_clock -period 10 -name default
config_interface -m_axi_max_widen_bitwidth 64
set bin_dir [file normalize "../out_small"]
csim_design -argv $bin_dir
csynth_design
cosim_design -argv $bin_dir
exit
