# Add Module05 RoPE and Module08 QK/softmax-attention IPs to the current
# RMSNorm + KV/GQA + LM Head + 04/10/11 + SwiGLU AXU9EG Vivado project.
#
# Expected base project:
#   D:/FPGA_PRO/rmsnorm_axu9egkv_gqa_lmhead/rmsnorm_axu9eg.xpr
#
# Usage in Vivado Tcl Console:
#   source D:/master/yan/LLM/code/Fpga_deploy_qwen25-github/tools/add_modules_05_08_to_current_vivado.tcl
#
# Optional overrides:
#   set ::env(BASE_XPR) D:/FPGA_PRO/rmsnorm_axu9egkv_gqa_lmhead/rmsnorm_axu9eg.xpr
#   set ::env(M05_ROPE_IP_REPO) D:/path/to/module/05_rope/ip_repo/m5_rope_D64
#   set ::env(M08_QK_SOFTMAX_IP_REPO) D:/path/to/module/08_qk_softmax/ip_repo/m8_attn_D64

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

proc connect_pin_to_existing_net {source_name target_name} {
    set source [optional_pin $source_name]
    set target [optional_pin $target_name]
    if {$source eq ""} { error "Source pin '$source_name' was not found." }
    if {$target eq ""} { error "Target pin '$target_name' was not found." }

    set source_net [pin_net_of $source_name]
    if {$source_net eq ""} {
        error "Source pin '$source_name' is not connected to any net."
    }

    set target_net [pin_net_of $target_name]
    if {$target_net ne ""} {
        if {$target_net eq $source_net} {
            puts "KEEP: $target_name already on $source_net"
            return
        }
        disconnect_bd_net $target_net $target
        puts "DISCONNECT: $target_name from $target_net"
    }
    connect_bd_net -net $source_net $target
    puts "CONNECT NET: $target_name -> existing net $source_net"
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
    if {[llength $segs] != 1} {
        set segs [get_bd_addr_segs -quiet ${cell}/S_AXI/Reg]
    }
    if {[llength $segs] == 1} {
        set seg [lindex $segs 0]
        set_property OFFSET $base $seg
        set_property RANGE $range $seg
        puts "ADDR: $cell -> $base range $range"
    } else {
        puts "WARN: cannot find address segment for $cell"
    }
}

proc ensure_xlconstant {name value} {
    if {[llength [get_bd_cells -quiet $name]] == 0} {
        create_bd_cell -type ip -vlnv xilinx.com:ip:xlconstant:* $name
        puts "CREATE: $name"
    }
    set_property -dict [list CONFIG.CONST_WIDTH {32} CONFIG.CONST_VAL $value] [get_bd_cells $name]
    return $name
}

proc connect_const {const_cell target_pin} {
    set source_pin ${const_cell}/dout
    if {[pin_net_of $source_pin] eq ""} {
        connect_pin_to_net_if_needed $source_pin $target_pin
    } else {
        connect_pin_to_existing_net $source_pin $target_pin
    }
}

proc ensure_ap_ctrl_gpio {gpio_cell concat_cell ip_cell} {
    if {[llength [get_bd_cells -quiet $gpio_cell]] == 0} {
        create_bd_cell -type ip -vlnv xilinx.com:ip:axi_gpio:* $gpio_cell
        puts "CREATE: $gpio_cell"
    }
    set_property -dict [list \
        CONFIG.C_GPIO_WIDTH {1} \
        CONFIG.C_ALL_OUTPUTS {1} \
        CONFIG.C_IS_DUAL {1} \
        CONFIG.C_GPIO2_WIDTH {3} \
        CONFIG.C_ALL_INPUTS_2 {1} \
    ] [get_bd_cells $gpio_cell]

    if {[llength [get_bd_cells -quiet $concat_cell]] == 0} {
        create_bd_cell -type ip -vlnv xilinx.com:ip:xlconcat:* $concat_cell
        puts "CREATE: $concat_cell"
    }
    set_property CONFIG.NUM_PORTS {3} [get_bd_cells $concat_cell]

    connect_pin_to_net_if_needed ${gpio_cell}/gpio_io_o ${ip_cell}/ap_start
    connect_pin_to_net_if_needed ${ip_cell}/ap_done ${concat_cell}/In0
    connect_pin_to_net_if_needed ${ip_cell}/ap_idle ${concat_cell}/In1
    connect_pin_to_net_if_needed ${ip_cell}/ap_ready ${concat_cell}/In2
    connect_pin_to_net_if_needed ${concat_cell}/dout ${gpio_cell}/gpio2_io_i
}

set default_xpr "D:/FPGA_PRO/rmsnorm_axu9egkv_gqa_lmhead/rmsnorm_axu9eg.xpr"
set project_is_open [expr {[llength [get_projects -quiet]] > 0}]
set base_xpr [file normalize [env_or_default BASE_XPR $default_xpr]]
if {!$project_is_open && ![file exists $base_xpr]} {
    error "Vivado project does not exist: $base_xpr"
}

set repo_root "D:/master/yan/LLM/code/Fpga_deploy_qwen25-github"
set rope_repo [find_repo M05_ROPE_IP_REPO [file join $repo_root "module" "05_rope" "ip_repo" "m5_rope_D64"]]
set qk_repo [find_repo M08_QK_SOFTMAX_IP_REPO [file join $repo_root "module" "08_qk_softmax" "ip_repo" "m8_attn_D64"]]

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
foreach repo [list $rope_repo $qk_repo] {
    if {[lsearch -exact $ip_repos $repo] < 0} {
        lappend ip_repos $repo
    }
}
set_property ip_repo_paths $ip_repos [current_project]
update_ip_catalog

set rope_vlnv [first_ipdef {VLNV =~ "xilinx.com:hls:m5_rope_D64:*"} "Module05 RoPE"]
set qk_vlnv [first_ipdef {VLNV =~ "xilinx.com:hls:m8_attn_D64:*"} "Module08 QK softmax attention"]

foreach cell {zynq_ultra_ps_e_0 proc_sys_reset_0 smartconnect_ctrl smartconnect_mem} {
    require_one_cell $cell
}

foreach pair [list \
    [list m5_rope_D64_0 $rope_vlnv] \
    [list m8_attn_D64_0 $qk_vlnv] \
] {
    set cell [lindex $pair 0]
    set vlnv [lindex $pair 1]
    if {[llength [get_bd_cells -quiet $cell]] == 0} {
        create_bd_cell -type ip -vlnv $vlnv $cell
        puts "CREATE: $cell"
    } else {
        puts "KEEP: $cell already exists"
    }
}

ensure_ap_ctrl_gpio m5_rope_ap_ctrl_gpio m5_rope_status_concat m5_rope_D64_0
ensure_ap_ctrl_gpio m8_attn_ap_ctrl_gpio m8_attn_status_concat m8_attn_D64_0

set ctrl_mi [get_property CONFIG.NUM_MI [get_bd_cells smartconnect_ctrl]]
if {$ctrl_mi < 10} {
    set_property CONFIG.NUM_MI {10} [get_bd_cells smartconnect_ctrl]
}

set mem_si [get_property CONFIG.NUM_SI [get_bd_cells smartconnect_mem]]
if {$mem_si < 5} {
    set_property CONFIG.NUM_SI {5} [get_bd_cells smartconnect_mem]
}
set_property CONFIG.NUM_MI {1} [get_bd_cells smartconnect_mem]

connect_intf_if_needed smartconnect_ctrl/M06_AXI m5_rope_D64_0/s_axi_control
connect_intf_if_needed smartconnect_ctrl/M07_AXI m8_attn_D64_0/s_axi_control
connect_intf_if_needed smartconnect_ctrl/M08_AXI m5_rope_ap_ctrl_gpio/S_AXI
connect_intf_if_needed smartconnect_ctrl/M09_AXI m8_attn_ap_ctrl_gpio/S_AXI
connect_intf_if_needed m5_rope_D64_0/m_axi_gmem smartconnect_mem/S03_AXI
connect_intf_if_needed m8_attn_D64_0/m_axi_gmem smartconnect_mem/S04_AXI

foreach target [list \
    m5_rope_D64_0/ap_clk \
    m8_attn_D64_0/ap_clk \
    m5_rope_ap_ctrl_gpio/s_axi_aclk \
    m8_attn_ap_ctrl_gpio/s_axi_aclk \
] {
    connect_pin_to_net_if_needed zynq_ultra_ps_e_0/pl_clk0 $target
}

foreach target [list \
    m5_rope_D64_0/ap_rst_n \
    m8_attn_D64_0/ap_rst_n \
    m5_rope_ap_ctrl_gpio/s_axi_aresetn \
    m8_attn_ap_ctrl_gpio/s_axi_aresetn \
] {
    connect_pin_to_net_if_needed proc_sys_reset_0/peripheral_aresetn $target
}

set const_1 [ensure_xlconstant m0508_const_1 1]
set const_2 [ensure_xlconstant m0508_const_2 2]
set const_7 [ensure_xlconstant m0508_const_7 7]
set const_14 [ensure_xlconstant m0508_const_14 14]
set const_64 [ensure_xlconstant m0508_const_64 64]

connect_const $const_1 m5_rope_D64_0/B
connect_const $const_1 m5_rope_D64_0/T
connect_const $const_14 m5_rope_D64_0/A
connect_const $const_2 m5_rope_D64_0/K

connect_const $const_1 m8_attn_D64_0/B
connect_const $const_1 m8_attn_D64_0/T
connect_const $const_2 m8_attn_D64_0/K
connect_const $const_7 m8_attn_D64_0/G
connect_const $const_64 m8_attn_D64_0/CL

assign_bd_address
set_ctrl_addr rmsnorm_layer0_prefi_0 0xA0000000 64K
set_ctrl_addr attention_output_projection_0 0xA0010000 64K
set_ctrl_addr attention_residual_add_0 0xA0020000 64K
set_ctrl_addr qkv_proj_0 0xA0030000 64K
set_ctrl_addr m5_rope_D64_0 0xA0040000 64K
set_ctrl_addr m8_attn_D64_0 0xA0050000 64K
set_ctrl_addr m5_rope_ap_ctrl_gpio 0xA0060000 64K
set_ctrl_addr m8_attn_ap_ctrl_gpio 0xA0070000 64K
set_ctrl_addr lm_head_argmax_0 0xA2000000 64K
set_ctrl_addr swiglu_mlp_0 0xA6000000 64K

validate_bd_design
save_bd_design
generate_target all [lindex $bd_file 0]
export_ip_user_files -of_objects [lindex $bd_file 0] -no_script -sync -force -quiet
update_compile_order -fileset sources_1

puts "ADD_MODULES_05_08_TO_CURRENT_VIVADO=PASS"
