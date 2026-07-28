# Repair stale/missing Zynq UltraScale+ PS output products after adding LM Head.
#
# Use from Vivado Tcl Console while the target project is open:
#   source D:/FPGA_PRO/rmsnorm_axu9egkv_gqa/repair_ps_ooc_after_lm_head.tcl
#
# Or in batch mode:
#   vivado -mode batch -source repair_ps_ooc_after_lm_head.tcl

proc env_or_default {name default_value} {
    if {[info exists ::env($name)] && $::env($name) ne ""} {
        return $::env($name)
    }
    return $default_value
}

set default_xpr "D:/FPGA_PRO/rmsnorm_axu9egkv_gqa_lmhead/rmsnorm_axu9eg.xpr"
set xpr_path [file normalize [env_or_default XPR $default_xpr]]
set opened_here 0

if {[llength [get_projects -quiet]] == 0} {
    if {![file exists $xpr_path]} {
        error "Vivado project does not exist: $xpr_path"
    }
    open_project $xpr_path
    set opened_here 1
} else {
    puts "Using already open project: [current_project]"
}

set bd_files [get_files -quiet */system_wrapper.bd]
if {[llength $bd_files] == 0} {
    set bd_files [get_files -quiet *.bd]
}
if {[llength $bd_files] != 1} {
    error "Expected exactly one BD file, found [llength $bd_files]: $bd_files"
}
set bd_file [lindex $bd_files 0]
puts "BD: $bd_file"

open_bd_design $bd_file
validate_bd_design
save_bd_design

set ps_xci [get_files -quiet */system_wrapper_zynq_ultra_ps_e_0_0.xci]
if {[llength $ps_xci] != 1} {
    error "Expected exactly one zynq_ultra_ps_e XCI, found [llength $ps_xci]: $ps_xci"
}
set ps_xci [lindex $ps_xci 0]
puts "PS XCI: $ps_xci"

puts "Resetting and regenerating BD/IP output products..."
catch {reset_target all $bd_file} msg
if {$msg ne ""} {
    puts "reset_target BD: $msg"
}
catch {reset_target all $ps_xci} msg
if {$msg ne ""} {
    puts "reset_target PS XCI: $msg"
}

generate_target all $bd_file
export_ip_user_files -of_objects $bd_file -no_script -sync -force -quiet
update_compile_order -fileset sources_1

set ps_synth_v [get_files -quiet */system_wrapper_zynq_ultra_ps_e_0_0/synth/system_wrapper_zynq_ultra_ps_e_0_0.v]
if {[llength $ps_synth_v] == 0} {
    set bd_dir [file dirname $bd_file]
    set ps_synth_v_path [file normalize [file join $bd_dir "ip" "system_wrapper_zynq_ultra_ps_e_0_0" "synth" "system_wrapper_zynq_ultra_ps_e_0_0.v"]]
    if {![file exists $ps_synth_v_path]} {
        error "PS synthesis wrapper is still missing after generate_target: $ps_synth_v_path"
    }
    puts "PS synthesis wrapper generated: $ps_synth_v_path"
} else {
    puts "PS synthesis wrapper generated: [lindex $ps_synth_v 0]"
}

set ps_run [get_runs -quiet system_wrapper_zynq_ultra_ps_e_0_0_synth_1]
if {[llength $ps_run] == 1} {
    puts "Resetting and launching failed PS OOC run..."
    reset_run $ps_run
    launch_runs $ps_run -jobs 4
    wait_on_run $ps_run
    set run_status [get_property STATUS $ps_run]
    puts "PS OOC run status: $run_status"
    if {[string match -nocase "*error*" $run_status] || [string match -nocase "*fail*" $run_status]} {
        error "PS OOC run still failed. Open its runme.log for details."
    }
} else {
    puts "WARN: PS OOC run not found; run Generate Output Products from GUI."
}

save_project
puts "REPAIR_PS_OOC_AFTER_LM_HEAD=PASS"

if {$opened_here} {
    close_project
}
