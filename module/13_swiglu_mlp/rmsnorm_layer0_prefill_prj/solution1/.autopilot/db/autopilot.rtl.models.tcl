set SynModuleInfo {
  {SRCNAME rmsnorm_layer0_prefill_Pipeline_load_weight_loop MODELNAME rmsnorm_layer0_prefill_Pipeline_load_weight_loop RTLNAME rmsnorm_layer0_prefill_rmsnorm_layer0_prefill_Pipeline_load_weight_loop
    SUBMODULES {
      {MODELNAME rmsnorm_layer0_prefill_flow_control_loop_pipe_sequential_init RTLNAME rmsnorm_layer0_prefill_flow_control_loop_pipe_sequential_init BINDTYPE interface TYPE internal_upc_flow_control INSTNAME rmsnorm_layer0_prefill_flow_control_loop_pipe_sequential_init_U}
    }
  }
  {SRCNAME rmsnorm_layer0_prefill_Pipeline_load_sum_loop MODELNAME rmsnorm_layer0_prefill_Pipeline_load_sum_loop RTLNAME rmsnorm_layer0_prefill_rmsnorm_layer0_prefill_Pipeline_load_sum_loop
    SUBMODULES {
      {MODELNAME rmsnorm_layer0_prefill_fadd_32ns_32ns_32_4_no_dsp_1 RTLNAME rmsnorm_layer0_prefill_fadd_32ns_32ns_32_4_no_dsp_1 BINDTYPE op TYPE fadd IMPL fabric LATENCY 3 ALLOW_PRAGMA 1}
      {MODELNAME rmsnorm_layer0_prefill_fmul_32ns_32ns_32_3_max_dsp_1 RTLNAME rmsnorm_layer0_prefill_fmul_32ns_32ns_32_3_max_dsp_1 BINDTYPE op TYPE fmul IMPL maxdsp LATENCY 2 ALLOW_PRAGMA 1}
      {MODELNAME rmsnorm_layer0_prefill_mux_164_32_1_1 RTLNAME rmsnorm_layer0_prefill_mux_164_32_1_1 BINDTYPE op TYPE mux IMPL auto LATENCY 0 ALLOW_PRAGMA 1}
    }
  }
  {SRCNAME rmsnorm_layer0_prefill_Pipeline_norm_loop MODELNAME rmsnorm_layer0_prefill_Pipeline_norm_loop RTLNAME rmsnorm_layer0_prefill_rmsnorm_layer0_prefill_Pipeline_norm_loop}
  {SRCNAME rmsnorm_layer0_prefill MODELNAME rmsnorm_layer0_prefill RTLNAME rmsnorm_layer0_prefill IS_TOP 1
    SUBMODULES {
      {MODELNAME rmsnorm_layer0_prefill_fadd_32ns_32ns_32_4_full_dsp_1 RTLNAME rmsnorm_layer0_prefill_fadd_32ns_32ns_32_4_full_dsp_1 BINDTYPE op TYPE fadd IMPL fulldsp LATENCY 3 ALLOW_PRAGMA 1}
      {MODELNAME rmsnorm_layer0_prefill_fdiv_32ns_32ns_32_9_no_dsp_1 RTLNAME rmsnorm_layer0_prefill_fdiv_32ns_32ns_32_9_no_dsp_1 BINDTYPE op TYPE fdiv IMPL fabric LATENCY 8 ALLOW_PRAGMA 1}
      {MODELNAME rmsnorm_layer0_prefill_fsqrt_32ns_32ns_32_8_no_dsp_1 RTLNAME rmsnorm_layer0_prefill_fsqrt_32ns_32ns_32_8_no_dsp_1 BINDTYPE op TYPE fsqrt IMPL fabric LATENCY 7 ALLOW_PRAGMA 1}
      {MODELNAME rmsnorm_layer0_prefill_weight_buffer RTLNAME rmsnorm_layer0_prefill_weight_buffer BINDTYPE storage TYPE ram IMPL auto LATENCY 2 ALLOW_PRAGMA 1}
      {MODELNAME rmsnorm_layer0_prefill_control_s_axi RTLNAME rmsnorm_layer0_prefill_control_s_axi BINDTYPE interface TYPE interface_s_axilite}
      {MODELNAME rmsnorm_layer0_prefill_gmem0_m_axi RTLNAME rmsnorm_layer0_prefill_gmem0_m_axi BINDTYPE interface TYPE interface_m_axi}
      {MODELNAME rmsnorm_layer0_prefill_gmem1_m_axi RTLNAME rmsnorm_layer0_prefill_gmem1_m_axi BINDTYPE interface TYPE interface_m_axi}
      {MODELNAME rmsnorm_layer0_prefill_gmem2_m_axi RTLNAME rmsnorm_layer0_prefill_gmem2_m_axi BINDTYPE interface TYPE interface_m_axi}
    }
  }
}
