# Add Module 16 LM Head to the existing RMSNorm + KV/GQA Vivado project.
#
# Base project:
#   D:/FPGA_PRO/rmsnorm_axu9egkv_gqa/rmsnorm_axu9eg.xpr
#
# This is an incremental script.  It does not recreate the project and does not
# rewire the already validated RMSNorm / KV/GQA data paths.
#
# Resulting new topology:
#
#   Existing control path:
#     zynq_ultra_ps_e_0/M_AXI_HPM0_FPD
#       -> smartconnect_ctrl/S00_AXI
#       -> smartconnect_ctrl/M00_AXI -> rmsnorm_layer0_prefi_0/s_axi_control
#       -> smartconnect_ctrl/M01_AXI -> lm_head_argmax_0/s_axi_control
#
#   New LM Head data path:
#     lm_head_argmax_0/m_axi_gmem_hidden
#     lm_head_argmax_0/m_axi_gmem_weight
#     lm_head_argmax_0/m_axi_gmem_history
#     lm_head_argmax_0/m_axi_gmem_logits
#       -> lmhead_smartconnect_psddr
#       -> zynq_ultra_ps_e_0/S_AXI_HP2_FPD
#       -> PS DDR
#
# KV/GQA keeps its original connections:
#   - control: zynq M_AXI_HPM1_FPD -> kvupdate_smartconnect_ctrl
#   - PS DDR: qkvupdate_smartconnect_psddr -> zynq S_AXI_HP1_FPD
#   - PL DDR: qkvupdate_smartconnect_plddr -> axi_clock_converter_0 -> ddr4_0
#
# Usage in Vivado Tcl Console:
#
#   source D:/master/yan/LLM/code/Fpga_deploy_qwen25-github/tools/add_lm_head_to_rmsnorm_axu9egkv_gqa.tcl
#
# Optional overrides:
#   set ::env(BASE_XPR) D:/FPGA_PRO/rmsnorm_axu9egkv_gqa/rmsnorm_axu9eg.xpr
#   set ::env(LM_HEAD_IP_REPO) D:/path/to/module/16_lm_head_optional/ip_repo/lm_head_argmax
#   set ::env(LM_HEAD_CTRL_BASE) 0xA2000000

proc env_or_default {name default_value} {
    if {[info exists ::env($name)] && $::env($name) ne ""} {
        return $::env($name)
    }
    return $default_value
}

proc require_one_cell {name} {
    set cells [get_bd_cells -quiet $name]
    if {[llength $cells] != 1} {
        error "Required BD cell '$name' was not found exactly once."
    }
    return [lindex $cells 0]
}

proc require_one_intf_pin {name} {
    set pins [get_bd_intf_pins -quiet $name]
    if {[llength $pins] != 1} {
        error "Required interface pin '$name' was not found exactly once."
    }
    return [lindex $pins 0]
}

proc optional_pin {name} {
    set pins [get_bd_pins -quiet $name]
    if {[llength $pins] > 0} {
        return [lindex $pins 0]
    }
    return ""
}

proc intf_net_of {pin_name} {
    set pins [get_bd_intf_pins -quiet $pin_name]
    if {[llength $pins] == 0} {
        return ""
    }
    set nets [get_bd_intf_nets -quiet -of_objects [lindex $pins 0]]
    if {[llength $nets] == 0} {
        return ""
    }
    return [lindex $nets 0]
}

proc pin_net_of {pin_name} {
    set pins [get_bd_pins -quiet $pin_name]
    if {[llength $pins] == 0} {
        return ""
    }
    set nets [get_bd_nets -quiet -of_objects [lindex $pins 0]]
    if {[llength $nets] == 0} {
        return ""
    }
    return [lindex $nets 0]
}

proc connect_intf_if_needed {from_name to_name} {
    set from_pin [require_one_intf_pin $from_name]
    set to_pin [require_one_intf_pin $to_name]
    set from_net [intf_net_of $from_name]
    set to_net [intf_net_of $to_name]

    if {$from_net ne "" && $to_net ne ""} {
        if {$from_net eq $to_net} {
            puts "KEEP: $from_name already connected to $to_name"
            return
        }
        error "Cannot connect $from_name to $to_name: both sides are already on different nets."
    }
    if {$from_net ne "" && $to_net eq ""} {
        error "Cannot connect $from_name to $to_name: source is already connected to $from_net."
    }
    if {$from_net eq "" && $to_net ne ""} {
        error "Cannot connect $from_name to $to_name: target is already connected to $to_net."
    }

    connect_bd_intf_net $from_pin $to_pin
    puts "CONNECT: $from_name -> $to_name"
}

proc connect_pin_to_net_if_needed {source_name target_name} {
    set source [optional_pin $source_name]
    set target [optional_pin $target_name]
    if {$source eq ""} {
        error "Source pin '$source_name' was not found."
    }
    if {$target eq ""} {
        puts "WARN: target pin '$target_name' was not found; skipped."
        return
    }

    set source_net [pin_net_of $source_name]
    set target_net [pin_net_of $target_name]
    if {$target_net ne ""} {
        if {$source_net ne "" && $source_net eq $target_net} {
            puts "KEEP: $target_name already on expected net."
            return
        }
        error "Target pin '$target_name' is already connected to a different net."
    }
    connect_bd_net $source $target
    puts "CONNECT NET: $source_name -> $target_name"
}

proc set_ps_property_if_supported {ps prop value} {
    if {[catch {set_property $prop $value $ps} msg]} {
        puts "WARN: Could not set $prop=$value on $ps: $msg"
    } else {
        puts "SET: $prop=$value"
    }
}

set default_base_xpr "D:/FPGA_PRO/rmsnorm_axu9egkv_gqa/rmsnorm_axu9eg.xpr"
set current_xpr ""
if {![catch {current_project} current_project_name]} {
    set project_file [get_property FILE_NAME [current_project]]
    if {$project_file ne ""} {
        set current_xpr [file normalize $project_file]
    }
}
set base_xpr [file normalize [env_or_default BASE_XPR [expr {$current_xpr ne "" ? $current_xpr : $default_base_xpr}]]]
if {![file exists $base_xpr]} {
    error "Base Vivado project does not exist: $base_xpr"
}

set script_dir [file normalize [file dirname [info script]]]
set repo_root [file normalize [file join $script_dir ".."]]
set default_lmh_candidates [list \
    [file join $repo_root "module" "16_lm_head_optional" "ip_repo" "lm_head_argmax"] \
    "D:/master/yan/LLM/code/Fpga_deploy_qwen25-github/module/16_lm_head_optional/ip_repo/lm_head_argmax" \
    "D:/master/yan/LLM/Fpga_deploy_qwen25-main/module/16_lm_head_optional/ip_repo/lm_head_argmax" \
]
set default_lmh_repo [lindex $default_lmh_candidates 0]
foreach candidate $default_lmh_candidates {
    if {[file exists [file join $candidate "component.xml"]]} {
        set default_lmh_repo $candidate
        break
    }
}
set lm_head_ip_repo [file normalize [env_or_default LM_HEAD_IP_REPO $default_lmh_repo]]
set lm_head_ctrl_base [env_or_default LM_HEAD_CTRL_BASE "0xA2000000"]

if {![file exists [file join $lm_head_ip_repo "component.xml"]]} {
    error "LM Head IP repository is missing component.xml: $lm_head_ip_repo"
}

if {$current_xpr eq "" || [file normalize $current_xpr] ne $base_xpr} {
    open_project $base_xpr
} else {
    puts "Using currently open Vivado project: $base_xpr"
}
set bd_file [get_files -quiet */system_wrapper.bd]
if {[llength $bd_file] != 1} {
    error "Expected exactly one system_wrapper.bd in the project, got: $bd_file"
}
open_bd_design [lindex $bd_file 0]
if {[current_bd_design] ne "system_wrapper"} {
    error "Expected current BD to be system_wrapper, got [current_bd_design]"
}

set ip_repos [get_property ip_repo_paths [current_project]]
if {[lsearch -exact $ip_repos $lm_head_ip_repo] < 0} {
    lappend ip_repos $lm_head_ip_repo
    set_property ip_repo_paths $ip_repos [current_project]
}
update_ip_catalog

set lmh_ipdefs [get_ipdefs -all -filter {VLNV =~ "xilinx.com:hls:lm_head_argmax:*"}]
if {[llength $lmh_ipdefs] == 0} {
    error "Cannot find lm_head_argmax IP definition in repo: $lm_head_ip_repo"
}
set lmh_vlnv [lindex $lmh_ipdefs 0]

foreach cell {
    zynq_ultra_ps_e_0
    proc_sys_reset_0
    smartconnect_ctrl
    rmsnorm_layer0_prefi_0
    qwen_kv_gqa_ddr_0
} {
    require_one_cell $cell
}

set ps [get_bd_cells zynq_ultra_ps_e_0]

# Enable HP2 for LM Head's four memory masters.  Existing HP0/HP1 paths are
# left untouched.
set_ps_property_if_supported $ps CONFIG.PSU__USE__S_AXI_GP4 {1}

if {[llength [get_bd_cells -quiet lm_head_argmax_0]] == 0} {
    create_bd_cell -type ip -vlnv $lmh_vlnv lm_head_argmax_0
    puts "CREATE: lm_head_argmax_0"
} else {
    puts "KEEP: lm_head_argmax_0 already exists"
}

if {[llength [get_bd_cells -quiet lmhead_smartconnect_psddr]] == 0} {
    create_bd_cell -type ip -vlnv xilinx.com:ip:smartconnect:* lmhead_smartconnect_psddr
    puts "CREATE: lmhead_smartconnect_psddr"
}
set_property -dict [list CONFIG.NUM_SI {4} CONFIG.NUM_MI {1}] \
    [get_bd_cells lmhead_smartconnect_psddr]

# Extend existing RMSNorm control SmartConnect from one MI to two MI ports.
# M00 keeps RMSNorm.  M01 is reserved for LM Head.
set current_ctrl_mi [get_property CONFIG.NUM_MI [get_bd_cells smartconnect_ctrl]]
if {$current_ctrl_mi < 2} {
    set_property CONFIG.NUM_MI {2} [get_bd_cells smartconnect_ctrl]
}

connect_intf_if_needed smartconnect_ctrl/M01_AXI lm_head_argmax_0/s_axi_control

connect_intf_if_needed lm_head_argmax_0/m_axi_gmem_hidden lmhead_smartconnect_psddr/S00_AXI
connect_intf_if_needed lm_head_argmax_0/m_axi_gmem_weight lmhead_smartconnect_psddr/S01_AXI
connect_intf_if_needed lm_head_argmax_0/m_axi_gmem_history lmhead_smartconnect_psddr/S02_AXI
connect_intf_if_needed lm_head_argmax_0/m_axi_gmem_logits lmhead_smartconnect_psddr/S03_AXI

if {[llength [get_bd_intf_pins -quiet zynq_ultra_ps_e_0/S_AXI_HP2_FPD]] != 1} {
    error "zynq_ultra_ps_e_0/S_AXI_HP2_FPD is not visible. Open the Zynq PS config and enable S_AXI_HP2_FPD, then rerun."
}
connect_intf_if_needed lmhead_smartconnect_psddr/M00_AXI zynq_ultra_ps_e_0/S_AXI_HP2_FPD

connect_pin_to_net_if_needed zynq_ultra_ps_e_0/pl_clk0 lm_head_argmax_0/ap_clk
connect_pin_to_net_if_needed zynq_ultra_ps_e_0/pl_clk0 lmhead_smartconnect_psddr/aclk
connect_pin_to_net_if_needed zynq_ultra_ps_e_0/pl_clk0 zynq_ultra_ps_e_0/saxihp2_fpd_aclk

connect_pin_to_net_if_needed proc_sys_reset_0/peripheral_aresetn lm_head_argmax_0/ap_rst_n
connect_pin_to_net_if_needed proc_sys_reset_0/peripheral_aresetn lmhead_smartconnect_psddr/aresetn

if {[catch {assign_bd_address} address_error]} {
    puts "WARNING: Automatic address assignment needs manual review: $address_error"
}

set ps_space [get_bd_addr_spaces -quiet zynq_ultra_ps_e_0/Data]
set lmh_ctrl_segs [get_bd_addr_segs -quiet lm_head_argmax_0/s_axi_control/*]
foreach seg $lmh_ctrl_segs {
    if {[catch {
        assign_bd_address -target_address_space $ps_space -offset $lm_head_ctrl_base -range 64K $seg
    } assign_error]} {
        puts "WARNING: Could not force LM Head control base $lm_head_ctrl_base for $seg: $assign_error"
        puts "         Review Address Editor manually and keep ps_runtime xparameters.h in sync."
    }
}

regenerate_bd_layout
validate_bd_design
save_bd_design

puts "LM_HEAD_ADD_TO_RMS_KV_BASE=PASS"
puts "Base project: $base_xpr"
puts "LM Head IP repo: $lm_head_ip_repo"
puts "LM Head control base requested: $lm_head_ctrl_base"
puts "Next: Generate Output Products -> Generate Bitstream -> Export Hardware XSA -> rebuild ps_runtime ELF."
