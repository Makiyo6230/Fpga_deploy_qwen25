set SynModuleInfo {
  {SRCNAME token_embedding_Pipeline_hidden_loop MODELNAME token_embedding_Pipeline_hidden_loop RTLNAME token_embedding_token_embedding_Pipeline_hidden_loop
    SUBMODULES {
      {MODELNAME token_embedding_flow_control_loop_pipe_sequential_init RTLNAME token_embedding_flow_control_loop_pipe_sequential_init BINDTYPE interface TYPE internal_upc_flow_control INSTNAME token_embedding_flow_control_loop_pipe_sequential_init_U}
    }
  }
  {SRCNAME token_embedding MODELNAME token_embedding RTLNAME token_embedding IS_TOP 1
    SUBMODULES {
      {MODELNAME token_embedding_mul_32s_32s_32_1_1 RTLNAME token_embedding_mul_32s_32s_32_1_1 BINDTYPE op TYPE mul IMPL auto LATENCY 0 ALLOW_PRAGMA 1}
      {MODELNAME token_embedding_control_s_axi RTLNAME token_embedding_control_s_axi BINDTYPE interface TYPE interface_s_axilite}
      {MODELNAME token_embedding_gmem_io_m_axi RTLNAME token_embedding_gmem_io_m_axi BINDTYPE interface TYPE interface_m_axi}
      {MODELNAME token_embedding_gmem_weight_m_axi RTLNAME token_embedding_gmem_weight_m_axi BINDTYPE interface TYPE interface_m_axi}
    }
  }
}
