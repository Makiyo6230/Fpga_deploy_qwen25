# This script segment is generated automatically by AutoPilot

# clear list
if {${::AESL::PGuard_autoexp_gen}} {
    cg_default_interface_gen_dc_begin
    cg_default_interface_gen_bundle_begin
    AESL_LIB_XILADAPTER::native_axis_begin
}

# Direct connection:
if {${::AESL::PGuard_autoexp_gen}} {
eval "cg_default_interface_gen_dc { \
    id 1 \
    name cols \
    type other \
    dir I \
    reset_level 1 \
    sync_rst true \
    corename dc_cols \
    op interface \
    ports { cols { I 32 vector } } \
} "
}

# Direct connection:
if {${::AESL::PGuard_autoexp_gen}} {
eval "cg_default_interface_gen_dc { \
    id 2 \
    name sext_ln50 \
    type other \
    dir I \
    reset_level 1 \
    sync_rst true \
    corename dc_sext_ln50 \
    op interface \
    ports { sext_ln50 { I 32 vector } } \
} "
}

# Direct connection:
if {${::AESL::PGuard_autoexp_gen}} {
eval "cg_default_interface_gen_dc { \
    id 3 \
    name embedding_table \
    type other \
    dir I \
    reset_level 1 \
    sync_rst true \
    corename dc_embedding_table \
    op interface \
    ports { embedding_table { I 64 vector } } \
} "
}

# Direct connection:
if {${::AESL::PGuard_autoexp_gen}} {
eval "cg_default_interface_gen_dc { \
    id 4 \
    name gmem_weight \
    type other \
    dir I \
    reset_level 1 \
    sync_rst true \
    corename dc_gmem_weight \
    op interface \
    ports { m_axi_gmem_weight_AWVALID { O 1 bit } m_axi_gmem_weight_AWREADY { I 1 bit } m_axi_gmem_weight_AWADDR { O 64 vector } m_axi_gmem_weight_AWID { O 1 vector } m_axi_gmem_weight_AWLEN { O 32 vector } m_axi_gmem_weight_AWSIZE { O 3 vector } m_axi_gmem_weight_AWBURST { O 2 vector } m_axi_gmem_weight_AWLOCK { O 2 vector } m_axi_gmem_weight_AWCACHE { O 4 vector } m_axi_gmem_weight_AWPROT { O 3 vector } m_axi_gmem_weight_AWQOS { O 4 vector } m_axi_gmem_weight_AWREGION { O 4 vector } m_axi_gmem_weight_AWUSER { O 1 vector } m_axi_gmem_weight_WVALID { O 1 bit } m_axi_gmem_weight_WREADY { I 1 bit } m_axi_gmem_weight_WDATA { O 16 vector } m_axi_gmem_weight_WSTRB { O 2 vector } m_axi_gmem_weight_WLAST { O 1 bit } m_axi_gmem_weight_WID { O 1 vector } m_axi_gmem_weight_WUSER { O 1 vector } m_axi_gmem_weight_ARVALID { O 1 bit } m_axi_gmem_weight_ARREADY { I 1 bit } m_axi_gmem_weight_ARADDR { O 64 vector } m_axi_gmem_weight_ARID { O 1 vector } m_axi_gmem_weight_ARLEN { O 32 vector } m_axi_gmem_weight_ARSIZE { O 3 vector } m_axi_gmem_weight_ARBURST { O 2 vector } m_axi_gmem_weight_ARLOCK { O 2 vector } m_axi_gmem_weight_ARCACHE { O 4 vector } m_axi_gmem_weight_ARPROT { O 3 vector } m_axi_gmem_weight_ARQOS { O 4 vector } m_axi_gmem_weight_ARREGION { O 4 vector } m_axi_gmem_weight_ARUSER { O 1 vector } m_axi_gmem_weight_RVALID { I 1 bit } m_axi_gmem_weight_RREADY { O 1 bit } m_axi_gmem_weight_RDATA { I 16 vector } m_axi_gmem_weight_RLAST { I 1 bit } m_axi_gmem_weight_RID { I 1 vector } m_axi_gmem_weight_RUSER { I 1 vector } m_axi_gmem_weight_RRESP { I 2 vector } m_axi_gmem_weight_BVALID { I 1 bit } m_axi_gmem_weight_BREADY { O 1 bit } m_axi_gmem_weight_BRESP { I 2 vector } m_axi_gmem_weight_BID { I 1 vector } m_axi_gmem_weight_BUSER { I 1 vector } } \
} "
}

# Direct connection:
if {${::AESL::PGuard_autoexp_gen}} {
eval "cg_default_interface_gen_dc { \
    id 5 \
    name trunc_ln58_2 \
    type other \
    dir I \
    reset_level 1 \
    sync_rst true \
    corename dc_trunc_ln58_2 \
    op interface \
    ports { trunc_ln58_2 { I 2 vector } } \
} "
}

# Direct connection:
if {${::AESL::PGuard_autoexp_gen}} {
eval "cg_default_interface_gen_dc { \
    id 6 \
    name gmem_io \
    type other \
    dir O \
    reset_level 1 \
    sync_rst true \
    corename dc_gmem_io \
    op interface \
    ports { m_axi_gmem_io_AWVALID { O 1 bit } m_axi_gmem_io_AWREADY { I 1 bit } m_axi_gmem_io_AWADDR { O 64 vector } m_axi_gmem_io_AWID { O 1 vector } m_axi_gmem_io_AWLEN { O 32 vector } m_axi_gmem_io_AWSIZE { O 3 vector } m_axi_gmem_io_AWBURST { O 2 vector } m_axi_gmem_io_AWLOCK { O 2 vector } m_axi_gmem_io_AWCACHE { O 4 vector } m_axi_gmem_io_AWPROT { O 3 vector } m_axi_gmem_io_AWQOS { O 4 vector } m_axi_gmem_io_AWREGION { O 4 vector } m_axi_gmem_io_AWUSER { O 1 vector } m_axi_gmem_io_WVALID { O 1 bit } m_axi_gmem_io_WREADY { I 1 bit } m_axi_gmem_io_WDATA { O 32 vector } m_axi_gmem_io_WSTRB { O 4 vector } m_axi_gmem_io_WLAST { O 1 bit } m_axi_gmem_io_WID { O 1 vector } m_axi_gmem_io_WUSER { O 1 vector } m_axi_gmem_io_ARVALID { O 1 bit } m_axi_gmem_io_ARREADY { I 1 bit } m_axi_gmem_io_ARADDR { O 64 vector } m_axi_gmem_io_ARID { O 1 vector } m_axi_gmem_io_ARLEN { O 32 vector } m_axi_gmem_io_ARSIZE { O 3 vector } m_axi_gmem_io_ARBURST { O 2 vector } m_axi_gmem_io_ARLOCK { O 2 vector } m_axi_gmem_io_ARCACHE { O 4 vector } m_axi_gmem_io_ARPROT { O 3 vector } m_axi_gmem_io_ARQOS { O 4 vector } m_axi_gmem_io_ARREGION { O 4 vector } m_axi_gmem_io_ARUSER { O 1 vector } m_axi_gmem_io_RVALID { I 1 bit } m_axi_gmem_io_RREADY { O 1 bit } m_axi_gmem_io_RDATA { I 32 vector } m_axi_gmem_io_RLAST { I 1 bit } m_axi_gmem_io_RID { I 1 vector } m_axi_gmem_io_RUSER { I 1 vector } m_axi_gmem_io_RRESP { I 2 vector } m_axi_gmem_io_BVALID { I 1 bit } m_axi_gmem_io_BREADY { O 1 bit } m_axi_gmem_io_BRESP { I 2 vector } m_axi_gmem_io_BID { I 1 vector } m_axi_gmem_io_BUSER { I 1 vector } } \
} "
}

# Direct connection:
if {${::AESL::PGuard_autoexp_gen}} {
eval "cg_default_interface_gen_dc { \
    id 7 \
    name phi_mul \
    type other \
    dir I \
    reset_level 1 \
    sync_rst true \
    corename dc_phi_mul \
    op interface \
    ports { phi_mul { I 63 vector } } \
} "
}

# Direct connection:
if {${::AESL::PGuard_autoexp_gen}} {
eval "cg_default_interface_gen_dc { \
    id 8 \
    name output_r \
    type other \
    dir I \
    reset_level 1 \
    sync_rst true \
    corename dc_output_r \
    op interface \
    ports { output_r { I 64 vector } } \
} "
}

# Direct connection:
if {${::AESL::PGuard_autoexp_gen}} {
eval "cg_default_interface_gen_dc { \
    id 9 \
    name valid_token \
    type other \
    dir I \
    reset_level 1 \
    sync_rst true \
    corename dc_valid_token \
    op interface \
    ports { valid_token { I 1 vector } } \
} "
}

# Direct connection:
if {${::AESL::PGuard_autoexp_gen}} {
eval "cg_default_interface_gen_dc { \
    id -1 \
    name ap_ctrl \
    type ap_ctrl \
    reset_level 1 \
    sync_rst true \
    corename ap_ctrl \
    op interface \
    ports { ap_start { I 1 bit } ap_ready { O 1 bit } ap_done { O 1 bit } ap_idle { O 1 bit } } \
} "
}


# Adapter definition:
set PortName ap_clk
set DataWd 1 
if {${::AESL::PGuard_autoexp_gen}} {
if {[info proc cg_default_interface_gen_clock] == "cg_default_interface_gen_clock"} {
eval "cg_default_interface_gen_clock { \
    id -2 \
    name ${PortName} \
    reset_level 1 \
    sync_rst true \
    corename apif_ap_clk \
    data_wd ${DataWd} \
    op interface \
}"
} else {
puts "@W \[IMPL-113\] Cannot find bus interface model in the library. Ignored generation of bus interface for '${PortName}'"
}
}


# Adapter definition:
set PortName ap_rst
set DataWd 1 
if {${::AESL::PGuard_autoexp_gen}} {
if {[info proc cg_default_interface_gen_reset] == "cg_default_interface_gen_reset"} {
eval "cg_default_interface_gen_reset { \
    id -3 \
    name ${PortName} \
    reset_level 1 \
    sync_rst true \
    corename apif_ap_rst \
    data_wd ${DataWd} \
    op interface \
}"
} else {
puts "@W \[IMPL-114\] Cannot find bus interface model in the library. Ignored generation of bus interface for '${PortName}'"
}
}



# merge
if {${::AESL::PGuard_autoexp_gen}} {
    cg_default_interface_gen_dc_end
    cg_default_interface_gen_bundle_end
    AESL_LIB_XILADAPTER::native_axis_end
}


# flow_control definition:
set InstName token_embedding_flow_control_loop_pipe_sequential_init_U
set CompName token_embedding_flow_control_loop_pipe_sequential_init
set name flow_control_loop_pipe_sequential_init
if {${::AESL::PGuard_autocg_gen} && ${::AESL::PGuard_autocg_ipmgen}} {
if {[info proc ::AESL_LIB_VIRTEX::xil_gen_UPC_flow_control] == "::AESL_LIB_VIRTEX::xil_gen_UPC_flow_control"} {
eval "::AESL_LIB_VIRTEX::xil_gen_UPC_flow_control { \
    name ${name} \
    prefix token_embedding_ \
}"
} else {
puts "@W \[IMPL-107\] Cannot find ::AESL_LIB_VIRTEX::xil_gen_UPC_flow_control, check your platform lib"
}
}


if {${::AESL::PGuard_rtl_comp_handler}} {
	::AP::rtl_comp_handler $CompName BINDTYPE interface TYPE internal_upc_flow_control INSTNAME $InstName
}


