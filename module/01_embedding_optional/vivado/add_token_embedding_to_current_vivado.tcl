# Add Module01 token_embedding to the current AXU9EG Vivado design.
#
# Expected base project:
#   D:/FPGA_PRO/rmsnorm_axu9egkv_gqa_lmhead/rmsnorm_axu9eg.xpr
#
# Usage:
#   source D:/master/yan/LLM/code/Fpga_deploy_qwen25-github/module/01_embedding_optional/vivado/add_token_embedding_to_current_vivado.tcl
#
# Optional overrides:
#   set ::env(BASE_XPR) D:/FPGA_PRO/rmsnorm_axu9egkv_gqa_lmhead/rmsnorm_axu9eg.xpr
#   set ::env(TOKEN_EMBEDDING_IP_REPO) D:/path/to/module/01_embedding_optional/ip_repo/token_embedding
#   set ::env(TOKEN_EMBEDDING_CTRL_BASE) 0xA0080000

proc env_or_default {name default_value} {
    if {[info exists ::env($name)] && $::env($name) ne ""} {
        return $::env($name)
    }
    return $default_value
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

proc set_ctrl_addr {cell base range} {
    set segs [get_bd_addr_segs -quiet ${cell}/s_axi_control/Reg]
    if {[llength $segs] == 1} {
        set seg [lindex $segs 0]
        set range_value $range
        if {$range eq "64K"} {
            set range_value 0x00010000
        }
        assign_bd_address -offset $base -range $range_value \
            -target_address_space [get_bd_addr_spaces zynq_ultra_ps_e_0/Data] \
            $seg -force
        puts "ADDR: $cell -> $base range $range"
    } else {
        puts "WARN: cannot find address segment for $cell"
    }
}

set script_dir [file normalize [file dirname [info script]]]
set repo_root [file normalize [file join $script_dir ".." ".." ".."]]
set base_xpr [file normalize [env_or_default BASE_XPR "D:/FPGA_PRO/rmsnorm_axu9egkv_gqa_lmhead/rmsnorm_axu9eg.xpr"]]
set token_repo [file normalize [env_or_default TOKEN_EMBEDDING_IP_REPO [file join $repo_root "module" "01_embedding_optional" "ip_repo" "token_embedding"]]]
set token_base [env_or_default TOKEN_EMBEDDING_CTRL_BASE "0xA0080000"]

if {![file exists $base_xpr]} {
    error "Vivado project not found: $base_xpr"
}
if {![file exists [file join $token_repo "component.xml"]]} {
    error "Token embedding IP repository is missing component.xml: $token_repo"
}

if {[llength [get_projects -quiet]] == 0} {
    open_project $base_xpr
}

set bd_file [get_files -quiet */system_wrapper.bd]
if {[llength $bd_file] == 0} {
    set bd_file [get_files -quiet *system_wrapper.bd]
}
if {[llength $bd_file] != 1} {
    error "Cannot find exactly one system_wrapper.bd in project."
}
open_bd_design [lindex $bd_file 0]

set ip_repos [get_property ip_repo_paths [current_project]]
if {[lsearch -exact $ip_repos $token_repo] < 0} {
    lappend ip_repos $token_repo
    set_property ip_repo_paths $ip_repos [current_project]
}
update_ip_catalog

set token_defs [get_ipdefs -all -filter {VLNV =~ "xilinx.com:hls:token_embedding:*"}]
if {[llength $token_defs] < 1} {
    error "Cannot find token_embedding IP definition in repo: $token_repo"
}
set token_vlnv [lindex $token_defs 0]

foreach cell {zynq_ultra_ps_e_0 proc_sys_reset_0 smartconnect_ctrl smartconnect_mem} {
    if {[llength [get_bd_cells -quiet $cell]] != 1} {
        error "Required BD cell '$cell' was not found."
    }
}

if {[llength [get_bd_cells -quiet token_embedding_0]] == 0} {
    create_bd_cell -type ip -vlnv $token_vlnv token_embedding_0
    puts "CREATE: token_embedding_0"
} else {
    puts "KEEP: token_embedding_0 already exists"
}

set ctrl_mi [get_property CONFIG.NUM_MI [get_bd_cells smartconnect_ctrl]]
if {$ctrl_mi < 11} {
    set_property CONFIG.NUM_MI {11} [get_bd_cells smartconnect_ctrl]
}

set mem_si [get_property CONFIG.NUM_SI [get_bd_cells smartconnect_mem]]
if {$mem_si < 16} {
    set_property CONFIG.NUM_SI {16} [get_bd_cells smartconnect_mem]
}
set_property CONFIG.NUM_MI {1} [get_bd_cells smartconnect_mem]

connect_intf_if_needed smartconnect_ctrl/M10_AXI token_embedding_0/s_axi_control
connect_intf_if_needed token_embedding_0/m_axi_gmem_io smartconnect_mem/S14_AXI
connect_intf_if_needed token_embedding_0/m_axi_gmem_weight smartconnect_mem/S15_AXI

connect_pin_to_net_if_needed zynq_ultra_ps_e_0/pl_clk0 token_embedding_0/ap_clk
connect_pin_to_net_if_needed proc_sys_reset_0/peripheral_aresetn token_embedding_0/ap_rst_n

assign_bd_address
set_ctrl_addr rmsnorm_layer0_prefi_0 0xA0000000 64K
set_ctrl_addr attention_output_projection_0 0xA0010000 64K
set_ctrl_addr attention_residual_add_0 0xA0020000 64K
set_ctrl_addr qkv_proj_0 0xA0030000 64K
set_ctrl_addr m5_rope_D64_0 0xA0040000 64K
set_ctrl_addr m8_attn_D64_0 0xA0050000 64K
set_ctrl_addr m5_rope_ap_ctrl_gpio 0xA0060000 64K
set_ctrl_addr m8_attn_ap_ctrl_gpio 0xA0070000 64K
set_ctrl_addr token_embedding_0 $token_base 64K
set_ctrl_addr lm_head_argmax_0 0xA2000000 64K
set_ctrl_addr swiglu_mlp_0 0xA6000000 64K

validate_bd_design
save_bd_design
generate_target all [lindex $bd_file 0]
export_ip_user_files -of_objects [lindex $bd_file 0] -no_script -sync -force -quiet
update_compile_order -fileset sources_1

puts "ADD_TOKEN_EMBEDDING_TO_CURRENT_VIVADO=PASS"
