set module_dir [file normalize [file dirname [info script]]]
set hls_dll_dir {D:/install/Xilinx/Vitis_HLS/2021.1/lib/win64.o}
set ::env(PATH) "$hls_dll_dir;$::env(PATH)"

set build_dir [file join $module_dir "build"]
file mkdir $build_dir
cd $build_dir
open_project -reset token_embedding_csim
set_top token_embedding
add_files [file join $module_dir "src" "token_embedding_kernel.cpp"] -cflags "-I[file join $module_dir include] -DTOKEN_EMBEDDING_COSIM_SMALL"
add_files -tb [file join $module_dir "tb" "token_embedding_tb.cpp"] -cflags "-I[file join $module_dir include] -DTOKEN_EMBEDDING_COSIM_SMALL"
open_solution -reset solution1
set_part {xczu9eg-ffvb1156-2-i}
create_clock -period 5 -name default
csim_design
exit
