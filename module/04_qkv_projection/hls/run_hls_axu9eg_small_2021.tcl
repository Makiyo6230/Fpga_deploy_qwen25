# Reduced QKV CSim/CSynth/CoSim for the connected AXU9EGB board.

open_project m4u
set_top qkv_proj
set flags [join [list \
    "-I." \
    "-DQKV_H=16" "-DQKV_A=2" "-DQKV_KVH=1" "-DQKV_D=8" \
    "-DQKV_T_MAX=4" "-DQKV_X_DEPTH=64" \
    "-DQKV_WQ_DEPTH=256" "-DQKV_WK_DEPTH=128" "-DQKV_WV_DEPTH=128" \
    "-DQKV_BQ_DEPTH=16" "-DQKV_BK_DEPTH=8" "-DQKV_BV_DEPTH=8" \
    "-DQKV_Q_DEPTH=64" "-DQKV_K_DEPTH=32" "-DQKV_V_DEPTH=32" \
] " "]
add_files qkv_kernel.cpp -cflags $flags
add_files -tb qkv_tb.cpp -cflags $flags

open_solution s -flow_target vivado -reset
set_part {xczu9eg-ffvb1156-2-i}
create_clock -period 10 -name default
config_interface -m_axi_max_widen_bitwidth 64

set bin_dir [file normalize "../out_small"]
csim_design -argv $bin_dir
csynth_design
cosim_design -argv $bin_dir
exit
