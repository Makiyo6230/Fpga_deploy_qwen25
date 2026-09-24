set script_dir [file normalize [file dirname [info script]]]
cd $script_dir

set flow "all"
if {[info exists ::argv] && [llength $::argv] > 0} {
    foreach arg $::argv {
        if {$arg == "csim" || $arg == "csynth" || $arg == "cosim" || $arg == "export" || $arg == "all"} {
            set flow $arg
        }
    }
}
puts "INFO: requested flow: $flow"

if {![file exists "$script_dir/data/input_bf16.bin"]} {
    puts "ERROR: data/input_bf16.bin is missing. Run scripts/prepare_rmsnorm_data.py first."
    exit 1
}

open_project -reset rmsnorm_layer0_prefill_prj
set_top rmsnorm_layer0_prefill

add_files src/rmsnorm.cpp
add_files src/rmsnorm.h
add_files -tb tb/tb_rmsnorm.cpp
add_files -tb data/input_bf16.bin
add_files -tb data/weight_bf16.bin
add_files -tb data/golden_bf16.bin

open_solution -reset solution1

if {[info exists ::env(HLS_PART)]} {
    set_part $::env(HLS_PART)
} else {
    puts "ERROR: HLS_PART is not set. Example: set HLS_PART=xczu7ev-ffvc1156-2-e"
    exit 1
}

create_clock -period 10 -name default

if {$flow == "csim" || $flow == "all"} {
    csim_design
}

if {$flow == "csynth" || $flow == "cosim" || $flow == "export" || $flow == "all"} {
    csynth_design
}

if {$flow == "cosim" || $flow == "export" || $flow == "all"} {
    cosim_design
}

if {$flow == "export" || $flow == "all"} {
    export_design -format ip_catalog
}

exit
