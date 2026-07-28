# Vivado 2021.1 template for integrating RMSNorm, KV/GQA DDR and LM Head
# into one Zynq UltraScale+ MPSoC block design.
#
# Usage from Vivado Tcl shell or batch mode:
#
#   set ::env(RMSNORM_IP_REPO) D:/path/to/rmsnorm/ip_repo
#   set ::env(KV_GQA_IP_REPO)  D:/path/to/kv_gqa/ip_repo
#   source D:/master/yan/LLM/code/Fpga_deploy_qwen25-github/tools/create_qwen25_rms_kv_lm_head_bd.tcl
#
# Optional overrides:
#   ::env(QWEN25_BD_PROJECT_DIR)
#   ::env(QWEN25_BD_PROJECT_NAME)
#   ::env(QWEN25_BD_NAME)
#   ::env(QWEN25_PART)
#   ::env(RMSNORM_IP_VLNV)
#   ::env(KV_GQA_IP_VLNV)
#   ::env(LM_HEAD_IP_REPO)
#   ::env(LM_HEAD_IP_VLNV)
#
# The script intentionally keeps the runtime topology simple:
#   PS M_AXI_HPM0_FPD -> SmartConnect -> each IP s_axi_control
#   all IP m_axi*     -> SmartConnect -> PS S_AXI_HP0_FPD -> DDR
#
# Check all addresses after the script finishes. Board presets and PS DDR/MIO
# settings are board-specific; this script focuses on the PL IP topology.

proc env_or_default {name default_value} {
    if {[info exists ::env($name)] && $::env($name) ne ""} {
        return $::env($name)
    }
    return $default_value
}

proc first_existing_pin {patterns} {
    foreach pattern $patterns {
        set pins [get_bd_pins -quiet $pattern]
        if {[llength $pins] > 0} {
            return [lindex $pins 0]
        }
    }
    return ""
}

proc first_existing_intf_pin {patterns} {
    foreach pattern $patterns {
        set pins [get_bd_intf_pins -quiet $pattern]
        if {[llength $pins] > 0} {
            return [lindex $pins 0]
        }
    }
    return ""
}

proc require_ipdef {label pattern} {
    set defs [get_ipdefs -all -filter "VLNV =~ \"$pattern\""]
    if {[llength $defs] == 0} {
        error "Cannot find $label IP definition with pattern: $pattern"
    }
    if {[llength $defs] > 1} {
        puts "WARN: Multiple $label IP definitions matched '$pattern'; using [lindex $defs 0]"
    }
    return [lindex $defs 0]
}

proc connect_if_exists {from_pin to_pin description} {
    if {$from_pin eq "" || $to_pin eq ""} {
        puts "WARN: skip $description because one side is missing: '$from_pin' -> '$to_pin'"
        return 0
    }
    connect_bd_intf_net $from_pin $to_pin
    return 1
}

proc connect_net_if_exists {from_pin to_pins description} {
    if {$from_pin eq ""} {
        puts "WARN: skip $description because source pin is missing"
        return
    }
    foreach to_pin $to_pins {
        if {$to_pin ne ""} {
            connect_bd_net $from_pin $to_pin
        }
    }
}

set script_dir [file normalize [file dirname [info script]]]
set repo_root [file normalize [file join $script_dir ".."]]

set part_name [env_or_default QWEN25_PART "xczu9eg-ffvb1156-2-i"]
set project_name [env_or_default QWEN25_BD_PROJECT_NAME "qwen25_rms_kv_lm_head"]
set design_name [env_or_default QWEN25_BD_NAME "qwen25_rms_kv_lm_head_bd"]
set project_dir [file normalize [env_or_default QWEN25_BD_PROJECT_DIR [file join $repo_root "build" $project_name]]]

set rmsnorm_ip_repo [file normalize [env_or_default RMSNORM_IP_REPO ""]]
set kv_gqa_ip_repo [file normalize [env_or_default KV_GQA_IP_REPO ""]]
set lm_head_ip_repo [file normalize [env_or_default LM_HEAD_IP_REPO [file join $repo_root "module" "16_lm_head_optional" "ip_repo" "lm_head_argmax"]]]

if {$rmsnorm_ip_repo eq "" || ![file exists [file join $rmsnorm_ip_repo "component.xml"]]} {
    error "Set RMSNORM_IP_REPO to an exported RMSNorm IP repository containing component.xml"
}
if {$kv_gqa_ip_repo eq "" || ![file exists [file join $kv_gqa_ip_repo "component.xml"]]} {
    error "Set KV_GQA_IP_REPO to an exported KV/GQA IP repository containing component.xml"
}
if {![file exists [file join $lm_head_ip_repo "component.xml"]]} {
    error "LM_HEAD_IP_REPO is missing component.xml: $lm_head_ip_repo"
}

create_project -force $project_name $project_dir -part $part_name
set_property target_language Verilog [current_project]
set_property simulator_language Mixed [current_project]
set_property ip_repo_paths [list $rmsnorm_ip_repo $kv_gqa_ip_repo $lm_head_ip_repo] [current_project]
update_ip_catalog

set rmsnorm_vlnv [env_or_default RMSNORM_IP_VLNV "*rmsnorm*"]
set kv_gqa_vlnv [env_or_default KV_GQA_IP_VLNV "*kv*gqa*"]
set lm_head_vlnv [env_or_default LM_HEAD_IP_VLNV "xilinx.com:hls:lm_head_argmax:*"]

set rmsnorm_ipdef [require_ipdef "RMSNorm" $rmsnorm_vlnv]
set kv_gqa_ipdef [require_ipdef "KV/GQA" $kv_gqa_vlnv]
set lm_head_ipdef [require_ipdef "LM_HEAD" $lm_head_vlnv]

create_bd_design $design_name

set ps [create_bd_cell -type ip -vlnv xilinx.com:ip:zynq_ultra_ps_e:* zynq_ultra_ps_e_0]
set_property -dict [list \
    CONFIG.PSU__CRL_APB__PL0_REF_CTRL__FREQMHZ {100} \
    CONFIG.PSU__PL_CLK0_BUF {TRUE} \
    CONFIG.PSU__USE__FABRIC__RST {1} \
    CONFIG.PSU__NUM_FABRIC_RESETS {1} \
    CONFIG.PSU__USE__M_AXI_GP0 {1} \
    CONFIG.PSU__USE__S_AXI_GP2 {1} \
] $ps

set rst [create_bd_cell -type ip -vlnv xilinx.com:ip:proc_sys_reset:* rst_ps_100m]
set ctrl_smc [create_bd_cell -type ip -vlnv xilinx.com:ip:smartconnect:* qwen25_ctrl_smc]
set mem_smc [create_bd_cell -type ip -vlnv xilinx.com:ip:smartconnect:* qwen25_mem_smc]

set rms [create_bd_cell -type ip -vlnv $rmsnorm_ipdef rmsnorm_0]
set kv [create_bd_cell -type ip -vlnv $kv_gqa_ipdef kv_gqa_ddr_0]
set lmh [create_bd_cell -type ip -vlnv $lm_head_ipdef lm_head_argmax_0]

set ctrl_pins [list]
foreach pair [list \
    [list $rms s_axi_control] \
    [list $kv s_axi_control] \
    [list $kv s_axi_control_r] \
    [list $lmh s_axi_control] \
] {
    set cell [lindex $pair 0]
    set ifname [lindex $pair 1]
    set pin [get_bd_intf_pins -quiet $cell/$ifname]
    if {[llength $pin] > 0} {
        lappend ctrl_pins [lindex $pin 0]
    }
}
set_property CONFIG.NUM_SI 1 $ctrl_smc
set_property CONFIG.NUM_MI [llength $ctrl_pins] $ctrl_smc

set ps_ctrl_master [first_existing_intf_pin [list \
    zynq_ultra_ps_e_0/M_AXI_HPM0_FPD \
    zynq_ultra_ps_e_0/M_AXI_HPM0_LPD \
    zynq_ultra_ps_e_0/M_AXI_GP0 \
]]
connect_if_exists $ps_ctrl_master [get_bd_intf_pins qwen25_ctrl_smc/S00_AXI] "PS control master"

set ctrl_index 0
foreach ctrl_pin $ctrl_pins {
    set mi_name [format "M%02d_AXI" $ctrl_index]
    connect_if_exists [get_bd_intf_pins qwen25_ctrl_smc/$mi_name] $ctrl_pin "control path $mi_name"
    incr ctrl_index
}

set mem_master_pins [list]
foreach cell [list $rms $kv $lmh] {
    foreach pin [get_bd_intf_pins -quiet $cell/m_axi*] {
        lappend mem_master_pins $pin
    }
}
set_property CONFIG.NUM_SI [llength $mem_master_pins] $mem_smc
set_property CONFIG.NUM_MI 1 $mem_smc

set mem_index 0
foreach mem_pin $mem_master_pins {
    set si_name [format "S%02d_AXI" $mem_index]
    connect_if_exists $mem_pin [get_bd_intf_pins qwen25_mem_smc/$si_name] "memory path $si_name"
    incr mem_index
}

set ps_ddr_slave [first_existing_intf_pin [list \
    zynq_ultra_ps_e_0/S_AXI_HP0_FPD \
    zynq_ultra_ps_e_0/S_AXI_HP0 \
    zynq_ultra_ps_e_0/S_AXI_GP2 \
]]
connect_if_exists [get_bd_intf_pins qwen25_mem_smc/M00_AXI] $ps_ddr_slave "PS DDR HP slave"

set pl_clk [first_existing_pin [list zynq_ultra_ps_e_0/pl_clk0 zynq_ultra_ps_e_0/FCLK_CLK0]]
set pl_resetn [first_existing_pin [list zynq_ultra_ps_e_0/pl_resetn0 zynq_ultra_ps_e_0/FCLK_RESET0_N]]
connect_net_if_exists $pl_clk [list \
    [get_bd_pins -quiet rst_ps_100m/slowest_sync_clk] \
    [get_bd_pins -quiet qwen25_ctrl_smc/aclk] \
    [get_bd_pins -quiet qwen25_mem_smc/aclk] \
    [get_bd_pins -quiet rmsnorm_0/ap_clk] \
    [get_bd_pins -quiet kv_gqa_ddr_0/ap_clk] \
    [get_bd_pins -quiet lm_head_argmax_0/ap_clk] \
    [first_existing_pin [list zynq_ultra_ps_e_0/maxihpm0_fpd_aclk zynq_ultra_ps_e_0/M_AXI_GP0_ACLK]] \
    [first_existing_pin [list zynq_ultra_ps_e_0/saxihp0_fpd_aclk zynq_ultra_ps_e_0/S_AXI_HP0_ACLK zynq_ultra_ps_e_0/S_AXI_GP2_ACLK]] \
] "PL clock"

connect_net_if_exists $pl_resetn [list [get_bd_pins -quiet rst_ps_100m/ext_reset_in]] "PS reset into proc_sys_reset"
set periph_resetn [get_bd_pins -quiet rst_ps_100m/peripheral_aresetn]
connect_net_if_exists $periph_resetn [list \
    [get_bd_pins -quiet qwen25_ctrl_smc/aresetn] \
    [get_bd_pins -quiet qwen25_mem_smc/aresetn] \
    [get_bd_pins -quiet rmsnorm_0/ap_rst_n] \
    [get_bd_pins -quiet kv_gqa_ddr_0/ap_rst_n] \
    [get_bd_pins -quiet lm_head_argmax_0/ap_rst_n] \
] "active-low peripheral reset"

assign_bd_address

proc try_assign_control_addr {cell ifname base range} {
    set segs [get_bd_addr_segs -quiet $cell/$ifname/*]
    if {[llength $segs] == 0} {
        puts "WARN: no address segment found for $cell/$ifname"
        return
    }
    set ps_space [get_bd_addr_spaces -quiet zynq_ultra_ps_e_0/Data]
    foreach seg $segs {
        catch {
            assign_bd_address -target_address_space $ps_space -offset $base -range $range $seg
        } result
        if {$result ne ""} {
            puts "INFO: assign $cell/$ifname at $base result: $result"
        }
    }
}

try_assign_control_addr rmsnorm_0 s_axi_control 0xA1000000 64K
try_assign_control_addr lm_head_argmax_0 s_axi_control 0xA0000000 64K
try_assign_control_addr kv_gqa_ddr_0 s_axi_control 0xB0000000 64K
try_assign_control_addr kv_gqa_ddr_0 s_axi_control_r 0xB0010000 64K

validate_bd_design
save_bd_design
make_wrapper -files [get_files $design_name.bd] -top
add_files -norecurse [file join $project_dir $project_name.srcs sources_1 bd $design_name hdl ${design_name}_wrapper.v]
update_compile_order -fileset sources_1

puts "QWEN25_RMS_KV_LM_HEAD_BD=CREATED"
puts "PROJECT=$project_dir"
puts "DESIGN=$design_name"
puts "NEXT=Generate Output Products, synthesize/implement, export XSA, then rebuild ps_runtime ELF."
