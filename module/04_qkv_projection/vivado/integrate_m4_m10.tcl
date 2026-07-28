if {$argc < 3} {
    puts "Usage: vivado -mode batch -source integrate_m4_m10.tcl -tclargs <base_project.xpr> <target_dir> <repo_root>"
    exit 2
}

set source_project [file normalize [lindex $argv 0]]
set target_dir [file normalize [lindex $argv 1]]
set repo_root [file normalize [lindex $argv 2]]
set target_name [file tail $target_dir]

set deploy_m4 [file join $repo_root module 04_qkv_projection ip_repo]
if {[file isdirectory $deploy_m4]} {
    set m4_repo $deploy_m4
    set m10_repo [file join $repo_root module 10_attention_out_proj ip_repo]
    set m11_repo [file join $repo_root module 11_residual_add ip_repo]
} else {
    set m4_repo [file join $repo_root module4_qkv hls export_axu9eg_full_2021 qkv_proj_ip]
    set m10_repo [file join $repo_root module10_attention_output_projection hls export_axu9eg_full_2021 attention_output_projection_ip]
    set m11_repo [file join $repo_root module11_attention_residual_add hls export_axu9eg_full_2021 attention_residual_add_ip]
}

open_project $source_project
save_project_as $target_name $target_dir -force

set_property ip_repo_paths [list \
    $m4_repo \
    $m10_repo \
    $m11_repo \
] [current_project]
update_ip_catalog

open_bd_design [get_files system.bd]

# Upgrade the existing Module 11 cell from fp32 v2.0 to BF16 v3.0.
foreach ip [get_ips -all -quiet *attention_residual_a_0*] {
    upgrade_ip $ip
}

set m10 [create_bd_cell -type ip \
    -vlnv user.org:llm:attention_output_projection:3.0 \
    attention_output_projection_0]
set m4 [create_bd_cell -type ip \
    -vlnv user.org:qkv:qkv_proj:3.0 \
    qkv_proj_0]

# Existing Module 11 uses M00 and S00..S02.
set_property -dict [list CONFIG.NUM_MI {3}] [get_bd_cells ps8_0_axi_periph]
set_property -dict [list CONFIG.NUM_SI {10}] [get_bd_cells axi_smc]

# AXI-Lite control.
connect_bd_intf_net \
    [get_bd_intf_pins ps8_0_axi_periph/M01_AXI] \
    [get_bd_intf_pins attention_output_projection_0/s_axi_control]
connect_bd_intf_net \
    [get_bd_intf_pins ps8_0_axi_periph/M02_AXI] \
    [get_bd_intf_pins qkv_proj_0/s_axi_control]

# Module 10 data masters.
connect_bd_intf_net \
    [get_bd_intf_pins attention_output_projection_0/m_axi_gmem0] \
    [get_bd_intf_pins axi_smc/S03_AXI]
connect_bd_intf_net \
    [get_bd_intf_pins attention_output_projection_0/m_axi_gmem1] \
    [get_bd_intf_pins axi_smc/S04_AXI]
connect_bd_intf_net \
    [get_bd_intf_pins attention_output_projection_0/m_axi_gmem2] \
    [get_bd_intf_pins axi_smc/S05_AXI]

# Module 4 data masters.
connect_bd_intf_net \
    [get_bd_intf_pins qkv_proj_0/m_axi_gmem0] \
    [get_bd_intf_pins axi_smc/S06_AXI]
connect_bd_intf_net \
    [get_bd_intf_pins qkv_proj_0/m_axi_gmem1] \
    [get_bd_intf_pins axi_smc/S07_AXI]
connect_bd_intf_net \
    [get_bd_intf_pins qkv_proj_0/m_axi_gmem2] \
    [get_bd_intf_pins axi_smc/S08_AXI]
connect_bd_intf_net \
    [get_bd_intf_pins qkv_proj_0/m_axi_gmem3] \
    [get_bd_intf_pins axi_smc/S09_AXI]

# Reuse the verified PL clock and active-low peripheral reset.
connect_bd_net -net zynq_ultra_ps_e_0_pl_clk0 \
    [get_bd_pins attention_output_projection_0/ap_clk] \
    [get_bd_pins qkv_proj_0/ap_clk] \
    [get_bd_pins ps8_0_axi_periph/M01_ACLK] \
    [get_bd_pins ps8_0_axi_periph/M02_ACLK]
connect_bd_net -net rst_ps8_0_96M_peripheral_aresetn \
    [get_bd_pins attention_output_projection_0/ap_rst_n] \
    [get_bd_pins qkv_proj_0/ap_rst_n] \
    [get_bd_pins ps8_0_axi_periph/M01_ARESETN] \
    [get_bd_pins ps8_0_axi_periph/M02_ARESETN]

assign_bd_address
regenerate_bd_layout
validate_bd_design
save_bd_design

make_wrapper -files [get_files system.bd] -top
set wrapper [get_files -quiet */system_wrapper.v]
if {[llength $wrapper] > 0} {
    add_files -norecurse $wrapper
}
set_property top system_wrapper [current_fileset]
update_compile_order -fileset sources_1

reset_run synth_1
launch_runs impl_1 -to_step write_bitstream -jobs 4
wait_on_run impl_1
puts "IMPL_STATUS=[get_property STATUS [get_runs impl_1]]"

open_run impl_1
report_timing_summary \
    -file $target_dir/system_wrapper_timing_summary.rpt
write_hw_platform -fixed -include_bit -force \
    -file $target_dir/system_wrapper.xsa

close_project
exit
