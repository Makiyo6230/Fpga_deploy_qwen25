# Add Module 04 QKV, Module 10 Attention Out Projection and Module 11
# Residual Add to the existing RMSNorm + KV/GQA + LM Head AXU9EG project.
#
# Expected base project:
#   D:/FPGA_PRO/rmsnorm_axu9egkv_gqa_lmhead/rmsnorm_axu9eg.xpr
#
# Usage in Vivado Tcl Console:
#   source D:/master/yan/LLM/code/Fpga_deploy_qwen25-github/tools/add_modules_04_10_11_to_rms_kv_lmhead.tcl
#
# Optional overrides:
#   set ::env(BASE_XPR) D:/FPGA_PRO/rmsnorm_axu9egkv_gqa_lmhead/rmsnorm_axu9eg.xpr
#   set ::env(M04_QKV_IP_REPO) D:/path/to/module/04_qkv_projection/ip_repo
#   set ::env(M10_ATTN_OUT_IP_REPO) D:/path/to/module/10_attention_out_proj/ip_repo
#   set ::env(M11_ADD_IP_REPO) D:/path/to/module/11_residual_add/ip_repo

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
    if {[llength $pins] == 0} { return "" }
    set nets [get_bd_intf_nets -quiet -of_objects [lindex $pins 0]]
    if {[llength $nets] == 0} { return "" }
    return [lindex $nets 0]
}

proc pin_net_of {pin_name} {
    set pins [get_bd_pins -quiet $pin_name]
    if {[llength $pins] == 0} { return "" }
    set nets [get_bd_nets -quiet -of_objects [lindex $pins 0]]
    if {[llength $nets] == 0} { return "" }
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
        error "Cannot connect $from_name to $to_name: both are already on different nets."
    }
    if {$from_net ne "" || $to_net ne ""} {
        error "Cannot connect $from_name to $to_name: one side is already connected."
    }
    connect_bd_intf_net $from_pin $to_pin
    puts "CONNECT: $from_name -> $to_name"
}

proc connect_pin_to_net_if_needed {source_name target_name} {
    set source [optional_pin $source_name]
    set target [optional_pin $target_name]
    if {$source eq ""} { error "Source pin '$source_name' was not found." }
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

proc find_repo {env_name default_path} {
    set repo [file normalize [env_or_default $env_name $default_path]]
    if {![file exists [file join $repo "component.xml"]]} {
        error "$env_name repository is missing component.xml: $repo"
    }
    return $repo
}

proc set_ctrl_addr {cell base range} {
    set segs [get_bd_addr_segs -quiet ${cell}/s_axi_control/Reg]
    if {[llength $segs] == 1} {
        set seg [lindex $segs 0]
        if {[catch {set_property OFFSET $base $seg} msg]} {
            error "Could not set $cell/s_axi_control OFFSET to $base: $msg"
        }
        if {[catch {set_property RANGE $range $seg} msg]} {
            error "Could not set $cell/s_axi_control RANGE to $range: $msg"
        }
        puts "ADDR: $cell/s_axi_control -> $base range $range"
    } else {
        puts "WARN: cannot find address segment for $cell/s_axi_control"
    }
}

set default_xpr "D:/FPGA_PRO/rmsnorm_axu9egkv_gqa_lmhead/rmsnorm_axu9eg.xpr"
set project_is_open [expr {[llength [get_projects -quiet]] > 0}]
set base_xpr [file normalize [env_or_default BASE_XPR $default_xpr]]
if {!$project_is_open && ![file exists $base_xpr]} {
    error "Vivado project does not exist: $base_xpr"
}

set repo_root "D:/master/yan/LLM/code/Fpga_deploy_qwen25-github"
set qkv_repo [find_repo M04_QKV_IP_REPO [file join $repo_root "module" "04_qkv_projection" "ip_repo"]]
set attn_out_repo [find_repo M10_ATTN_OUT_IP_REPO [file join $repo_root "module" "10_attention_out_proj" "ip_repo"]]
set add_repo [find_repo M11_ADD_IP_REPO [file join $repo_root "module" "11_residual_add" "ip_repo"]]

if {!$project_is_open} {
    open_project $base_xpr
} else {
    puts "Using currently open Vivado project: [current_project]"
}

set bd_file [get_files -quiet */system_wrapper.bd]
if {[llength $bd_file] != 1} {
    error "Expected exactly one system_wrapper.bd, got: $bd_file"
}
open_bd_design [lindex $bd_file 0]

set ip_repos [get_property ip_repo_paths [current_project]]
foreach repo [list $qkv_repo $attn_out_repo $add_repo] {
    if {[lsearch -exact $ip_repos $repo] < 0} {
        lappend ip_repos $repo
    }
}
set_property ip_repo_paths $ip_repos [current_project]
update_ip_catalog

set qkv_vlnv [lindex [get_ipdefs -all -filter {VLNV =~ "user.org:qkv:qkv_proj:*"}] 0]
set attn_out_vlnv [lindex [get_ipdefs -all -filter {VLNV =~ "user.org:llm:attention_output_projection:*"}] 0]
set add_vlnv [lindex [get_ipdefs -all -filter {VLNV =~ "user.org:llm:attention_residual_add:*"}] 0]
if {$qkv_vlnv eq "" || $attn_out_vlnv eq "" || $add_vlnv eq ""} {
    error "Could not find one or more Module04/10/11 IP definitions."
}

foreach cell {zynq_ultra_ps_e_0 proc_sys_reset_0 smartconnect_ctrl lm_head_argmax_0} {
    require_one_cell $cell
}
set ps [get_bd_cells zynq_ultra_ps_e_0]

set_ps_property_if_supported $ps CONFIG.PSU__USE__S_AXI_GP5 {1}

if {[llength [get_bd_cells -quiet qkv_proj_0]] == 0} {
    create_bd_cell -type ip -vlnv $qkv_vlnv qkv_proj_0
    puts "CREATE: qkv_proj_0"
}
if {[llength [get_bd_cells -quiet attention_output_projection_0]] == 0} {
    create_bd_cell -type ip -vlnv $attn_out_vlnv attention_output_projection_0
    puts "CREATE: attention_output_projection_0"
}
if {[llength [get_bd_cells -quiet attention_residual_add_0]] == 0} {
    create_bd_cell -type ip -vlnv $add_vlnv attention_residual_add_0
    puts "CREATE: attention_residual_add_0"
}
if {[llength [get_bd_cells -quiet m041011_smartconnect_psddr]] == 0} {
    create_bd_cell -type ip -vlnv xilinx.com:ip:smartconnect:* m041011_smartconnect_psddr
    puts "CREATE: m041011_smartconnect_psddr"
}
set_property -dict [list CONFIG.NUM_SI {10} CONFIG.NUM_MI {1}] [get_bd_cells m041011_smartconnect_psddr]

set current_ctrl_mi [get_property CONFIG.NUM_MI [get_bd_cells smartconnect_ctrl]]
if {$current_ctrl_mi < 5} {
    set_property CONFIG.NUM_MI {5} [get_bd_cells smartconnect_ctrl]
}
connect_intf_if_needed smartconnect_ctrl/M02_AXI qkv_proj_0/s_axi_control
connect_intf_if_needed smartconnect_ctrl/M03_AXI attention_output_projection_0/s_axi_control
connect_intf_if_needed smartconnect_ctrl/M04_AXI attention_residual_add_0/s_axi_control

connect_intf_if_needed qkv_proj_0/m_axi_gmem0 m041011_smartconnect_psddr/S00_AXI
connect_intf_if_needed qkv_proj_0/m_axi_gmem1 m041011_smartconnect_psddr/S01_AXI
connect_intf_if_needed qkv_proj_0/m_axi_gmem2 m041011_smartconnect_psddr/S02_AXI
connect_intf_if_needed qkv_proj_0/m_axi_gmem3 m041011_smartconnect_psddr/S03_AXI
connect_intf_if_needed attention_output_projection_0/m_axi_gmem0 m041011_smartconnect_psddr/S04_AXI
connect_intf_if_needed attention_output_projection_0/m_axi_gmem1 m041011_smartconnect_psddr/S05_AXI
connect_intf_if_needed attention_output_projection_0/m_axi_gmem2 m041011_smartconnect_psddr/S06_AXI
connect_intf_if_needed attention_residual_add_0/m_axi_gmem0 m041011_smartconnect_psddr/S07_AXI
connect_intf_if_needed attention_residual_add_0/m_axi_gmem1 m041011_smartconnect_psddr/S08_AXI
connect_intf_if_needed attention_residual_add_0/m_axi_gmem2 m041011_smartconnect_psddr/S09_AXI

if {[llength [get_bd_intf_pins -quiet zynq_ultra_ps_e_0/S_AXI_HP3_FPD]] != 1} {
    error "zynq_ultra_ps_e_0/S_AXI_HP3_FPD is not visible. Enable S_AXI_HP3_FPD and rerun."
}
connect_intf_if_needed m041011_smartconnect_psddr/M00_AXI zynq_ultra_ps_e_0/S_AXI_HP3_FPD

foreach target {
    qkv_proj_0/ap_clk
    attention_output_projection_0/ap_clk
    attention_residual_add_0/ap_clk
    m041011_smartconnect_psddr/aclk
    zynq_ultra_ps_e_0/saxihp3_fpd_aclk
} {
    connect_pin_to_net_if_needed zynq_ultra_ps_e_0/pl_clk0 $target
}

foreach target {
    qkv_proj_0/ap_rst_n
    attention_output_projection_0/ap_rst_n
    attention_residual_add_0/ap_rst_n
    m041011_smartconnect_psddr/aresetn
} {
    connect_pin_to_net_if_needed proc_sys_reset_0/peripheral_aresetn $target
}

assign_bd_address
set_ctrl_addr qkv_proj_0 0xA3000000 64K
set_ctrl_addr attention_output_projection_0 0xA4000000 64K
set_ctrl_addr attention_residual_add_0 0xA5000000 64K

validate_bd_design
save_bd_design
generate_target all [lindex $bd_file 0]
export_ip_user_files -of_objects [lindex $bd_file 0] -no_script -sync -force -quiet
update_compile_order -fileset sources_1

puts "ADD_MODULES_04_10_11_TO_RMS_KV_LMHEAD=PASS"
