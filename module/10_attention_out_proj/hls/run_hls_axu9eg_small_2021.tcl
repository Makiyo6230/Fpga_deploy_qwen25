open_project m10u
set_top attention_output_projection
set flags [join [list \
    "-I." "-DATTN_OUT_H=16" "-DATTN_OUT_T_MAX=4" \
    "-DATTN_OUT_X_DEPTH=64" "-DATTN_OUT_W_DEPTH=256" \
    "-DATTN_OUT_Y_DEPTH=64" \
] " "]
add_files attention_output_kernel.cpp -cflags $flags
add_files -tb attention_output_tb.cpp -cflags $flags
open_solution s -flow_target vivado -reset
set_part {xczu9eg-ffvb1156-2-i}
create_clock -period 10 -name default
config_interface -m_axi_max_widen_bitwidth 64
set bin_dir [file normalize "../out_small"]
csim_design -argv $bin_dir
csynth_design
cosim_design -argv $bin_dir
exit
