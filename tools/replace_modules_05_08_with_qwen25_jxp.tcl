# Replace old module 05/08 IPs with the revised qwen25_jxp BF16 IPs.
#
# New IPs:
#   qwen25_rope_bf16_0  @ 0xA0040000
#   qwen25_attn_bf16_0  @ 0xA0050000
#
# The old m5/m8 GPIO ap_start bridge is removed because the new HLS IPs use
# normal s_axi_control/ap_ctrl_hs.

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
    if {[llength $pins] > 0} { return [lindex $pins 0] }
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
    if {$from_net ne ""} {
        connect_bd_intf_net -intf_net $from_net $from_pin $to_pin
        puts "CONNECT EXISTING: $from_net -> $to_name"
        return
    }
    if {$to_net ne ""} {
        connect_bd_intf_net -intf_net $to_net $from_pin $to_pin
        puts "CONNECT EXISTING: $to_net -> $from_name"
        return
    }
    connect_bd_intf_net $from_pin $to_pin
    puts "CONNECT: $from_name -> $to_name"
}

proc connect_pin_to_net_if_needed {source_name target_name} {
    set source [optional_pin $source_name]
    set target [optional_pin $target_name]
    if {$source eq ""} { error "Source pin '$source_name' was not found." }
    if {$target eq ""} { error "Target pin '$target_name' was not found." }
    set source_net [pin_net_of $source_name]
    set target_net [pin_net_of $target_name]
    if {$target_net ne ""} {
        if {$source_net ne "" && $source_net eq $target_net} {
            puts "KEEP: $target_name already on expected net."
            return
        }
        error "Target pin '$target_name' is already connected to a different net."
    }
    if {$source_net ne ""} {
        connect_bd_net -net $source_net $source $target
    } else {
        connect_bd_net $source $target
    }
    puts "CONNECT NET: $source_name -> $target_name"
}

proc find_repo {env_name default_path} {
    set repo [file normalize [env_or_default $env_name $default_path]]
    if {![file exists [file join $repo "component.xml"]]} {
        error "$env_name repository is missing component.xml: $repo"
    }
    return $repo
}

proc first_ipdef {filter_expr description} {
    set defs [get_ipdefs -all -filter $filter_expr]
    if {[llength $defs] < 1} {
        error "Could not find IP definition for $description with filter: $filter_expr"
    }
    return [lindex $defs 0]
}

proc set_ctrl_addr {cell base range} {
    set segs [get_bd_addr_segs -quiet ${cell}/s_axi_control/Reg]
    if {[llength $segs] == 1} {
        assign_bd_address \
            -offset $base \
            -range $range \
            -target_address_space [get_bd_addr_spaces zynq_ultra_ps_e_0/Data] \
            [lindex $segs 0] \
            -force
        puts "ADDR: $cell -> $base range $range"
    } else {
        puts "WARN: cannot find address segment for $cell"
    }
}

proc delete_cells_if_present {names} {
    foreach name $names {
        set cell [get_bd_cells -quiet $name]
        if {[llength $cell] > 0} {
            puts "DELETE: $name"
            delete_bd_objs [get_bd_cells -quiet $name]
        }
    }
}

proc delete_nets_if_present {names} {
    foreach name $names {
        set net [get_bd_nets -quiet $name]
        if {[llength $net] > 0} {
            puts "DELETE NET: $name"
            delete_bd_objs [get_bd_nets -quiet $name]
        }
    }
}

set default_xpr "D:/FPGA_PRO/rmsnorm_axu9egkv_gqa_lmhead/rmsnorm_axu9eg.xpr"
set repo_root "D:/master/yan/LLM/code/Fpga_deploy_qwen25-github"
set base_xpr [file normalize [env_or_default BASE_XPR $default_xpr]]
set project_is_open [expr {[llength [get_projects -quiet]] > 0}]

if {!$project_is_open && ![file exists $base_xpr]} {
    error "Vivado project does not exist: $base_xpr"
}

if {!$project_is_open} {
    open_project $base_xpr
} else {
    puts "Using currently open Vivado project: [current_project]"
}

set rope_repo [find_repo M05_ROPE_IP_REPO [file join $repo_root "module" "05_rope" "ip_repo" "qwen25_rope_bf16"]]
set attn_repo [find_repo M08_ATTN_IP_REPO [file join $repo_root "module" "08_qk_softmax" "ip_repo" "qwen25_attn_bf16"]]

set ip_repos [get_property ip_repo_paths [current_project]]
foreach repo [list $rope_repo $attn_repo] {
    set found 0
    foreach existing $ip_repos {
        if {[string equal -nocase [file normalize $existing] [file normalize $repo]]} {
            set found 1
        }
    }
    if {!$found} { lappend ip_repos $repo }
}
set_property ip_repo_paths $ip_repos [current_project]
update_ip_catalog -rebuild

set bd_file [get_files -quiet */system_wrapper.bd]
if {[llength $bd_file] != 1} {
    error "Expected exactly one system_wrapper.bd, got: $bd_file"
}
open_bd_design [lindex $bd_file 0]

delete_cells_if_present {
    m5_rope_D64_0
    m8_attn_D64_0
    m5_rope_ap_ctrl_gpio
    m5_rope_status_concat
    m8_attn_ap_ctrl_gpio
    m8_attn_status_concat
    m0508_const_1
    m0508_const_2
    m0508_const_7
    m0508_const_14
    m0508_const_64
}

delete_nets_if_present {
    m0508_const_1_dout
    m0508_const_2_dout
    m0508_const_7_dout
    m0508_const_14_dout
    m0508_const_64_dout
    m5_rope_D64_0_ap_done
    m5_rope_D64_0_ap_idle
    m5_rope_D64_0_ap_ready
    m5_rope_ap_ctrl_gpio_gpio_io_o
    m5_rope_status_concat_dout
    m8_attn_D64_0_ap_done
    m8_attn_D64_0_ap_idle
    m8_attn_D64_0_ap_ready
    m8_attn_ap_ctrl_gpio_gpio_io_o
    m8_attn_status_concat_dout
}

set rope_vlnv [first_ipdef {VLNV =~ "xilinx.com:hls:qwen25_rope_bf16:*"} "qwen25_jxp RoPE BF16"]
set attn_vlnv [first_ipdef {VLNV =~ "xilinx.com:hls:qwen25_attn_bf16:*"} "qwen25_jxp unified attention BF16"]

if {[llength [get_bd_cells -quiet qwen25_rope_bf16_0]] == 0} {
    create_bd_cell -type ip -vlnv $rope_vlnv qwen25_rope_bf16_0
    puts "CREATE: qwen25_rope_bf16_0"
}
if {[llength [get_bd_cells -quiet qwen25_attn_bf16_0]] == 0} {
    create_bd_cell -type ip -vlnv $attn_vlnv qwen25_attn_bf16_0
    puts "CREATE: qwen25_attn_bf16_0"
}

require_one_cell smartconnect_ctrl
require_one_cell smartconnect_mem
set_property CONFIG.NUM_MI {8} [get_bd_cells smartconnect_ctrl]
set_property -dict [list CONFIG.NUM_SI {14} CONFIG.NUM_MI {1}] [get_bd_cells smartconnect_mem]

connect_intf_if_needed smartconnect_ctrl/M06_AXI qwen25_rope_bf16_0/s_axi_control
connect_intf_if_needed smartconnect_ctrl/M07_AXI qwen25_attn_bf16_0/s_axi_control

connect_intf_if_needed qwen25_rope_bf16_0/m_axi_gmem0 smartconnect_mem/S03_AXI
connect_intf_if_needed qwen25_rope_bf16_0/m_axi_gmem1 smartconnect_mem/S04_AXI
connect_intf_if_needed qwen25_rope_bf16_0/m_axi_gmem2 smartconnect_mem/S05_AXI
connect_intf_if_needed qwen25_rope_bf16_0/m_axi_gmem3 smartconnect_mem/S06_AXI
connect_intf_if_needed qwen25_rope_bf16_0/m_axi_gmem4 smartconnect_mem/S07_AXI
connect_intf_if_needed qwen25_rope_bf16_0/m_axi_gmem5 smartconnect_mem/S08_AXI
connect_intf_if_needed qwen25_attn_bf16_0/m_axi_gmem0 smartconnect_mem/S09_AXI
connect_intf_if_needed qwen25_attn_bf16_0/m_axi_gmem1 smartconnect_mem/S10_AXI
connect_intf_if_needed qwen25_attn_bf16_0/m_axi_gmem2 smartconnect_mem/S11_AXI
connect_intf_if_needed qwen25_attn_bf16_0/m_axi_gmem3 smartconnect_mem/S12_AXI
connect_intf_if_needed qwen25_attn_bf16_0/m_axi_gmem4 smartconnect_mem/S13_AXI

foreach target {
    qwen25_rope_bf16_0/ap_clk
    qwen25_attn_bf16_0/ap_clk
} {
    connect_pin_to_net_if_needed zynq_ultra_ps_e_0/pl_clk0 $target
}

foreach target {
    qwen25_rope_bf16_0/ap_rst_n
    qwen25_attn_bf16_0/ap_rst_n
} {
    connect_pin_to_net_if_needed proc_sys_reset_0/peripheral_aresetn $target
}

assign_bd_address
set_ctrl_addr qwen25_rope_bf16_0 0xA0040000 0x00010000
set_ctrl_addr qwen25_attn_bf16_0 0xA0050000 0x00010000

validate_bd_design
save_bd_design
generate_target all [get_files [lindex $bd_file 0]]

puts "REPLACE_MODULES_05_08_WITH_QWEN25_JXP=PASS"
