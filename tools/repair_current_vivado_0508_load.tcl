# Repair loader state for the current Vivado project after adding module 05/08.
#
# This script intentionally does not rebuild the block-design framework. It only
# refreshes the local HLS IP repositories, opens the BD, validates the expected
# 05/08 cells, and saves the project so Vivado GUI can load the design cleanly.

set default_project_dir {D:/FPGA_PRO/rmsnorm_axu9egkv_gqa_lmhead}
set default_repo_root {D:/master/yan/LLM/code/Fpga_deploy_qwen25-github}

if {[info exists ::env(VIVADO_PROJECT_DIR)]} {
    set project_dir $::env(VIVADO_PROJECT_DIR)
} else {
    set project_dir $default_project_dir
}

if {[info exists ::env(LLM_FPGA_REPO_ROOT)]} {
    set repo_root $::env(LLM_FPGA_REPO_ROOT)
} else {
    set repo_root $default_repo_root
}

set xpr [file join $project_dir rmsnorm_axu9eg.xpr]
set bd_file [file join $project_dir rmsnorm_axu9eg.srcs sources_1 bd system_wrapper system_wrapper.bd]

if {![file exists $xpr]} {
    error "Vivado project does not exist: $xpr"
}
if {![file exists $bd_file]} {
    error "Block design does not exist: $bd_file"
}

proc append_unique_path {paths new_path} {
    set normalized_new [file normalize $new_path]
    set result {}
    set found 0
    foreach path $paths {
        if {$path eq ""} {
            continue
        }
        set normalized_path [file normalize $path]
        lappend result $normalized_path
        if {[string equal -nocase $normalized_path $normalized_new]} {
            set found 1
        }
    }
    if {!$found} {
        lappend result $normalized_new
    }
    return $result
}

open_project $xpr

set rope_repo [file join $repo_root module 05_rope ip_repo m5_rope_D64]
set qk_repo [file join $repo_root module 08_qk_softmax ip_repo m8_attn_D64]
foreach repo [list $rope_repo $qk_repo] {
    if {![file exists [file join $repo component.xml]]} {
        error "Missing HLS IP component.xml: $repo"
    }
}

set ip_repos [get_property ip_repo_paths [current_project]]
set ip_repos [append_unique_path $ip_repos $rope_repo]
set ip_repos [append_unique_path $ip_repos $qk_repo]
set_property ip_repo_paths $ip_repos [current_project]
update_ip_catalog -rebuild

set rope_defs [get_ipdefs -all -quiet {xilinx.com:hls:m5_rope_D64:*}]
set qk_defs [get_ipdefs -all -quiet {xilinx.com:hls:m8_attn_D64:*}]
if {[llength $rope_defs] == 0} {
    error "Could not register m5_rope_D64 from $rope_repo"
}
if {[llength $qk_defs] == 0} {
    error "Could not register m8_attn_D64 from $qk_repo"
}
puts "IPDEF m5_rope_D64: [lindex $rope_defs 0]"
puts "IPDEF m8_attn_D64: [lindex $qk_defs 0]"

open_bd_design $bd_file

foreach cell {
    m5_rope_D64_0
    m8_attn_D64_0
    m5_rope_ap_ctrl_gpio
    m8_attn_ap_ctrl_gpio
    smartconnect_ctrl
    smartconnect_mem
} {
    if {[llength [get_bd_cells -quiet $cell]] != 1} {
        error "Expected BD cell not found exactly once: $cell"
    }
}

validate_bd_design
save_bd_design

puts "REPAIR_CURRENT_VIVADO_0508_LOAD=PASS"
