create_project prj -part xczu9eg-ffvb1156-2-i -force
set_property target_language verilog [current_project]
set vivado_ver [version -short]
set COE_DIR "../../syn/verilog"
source "D:/hls/rms0/rmsnorm_layer0_prefill_prj/solution1/syn/verilog/rmsnorm_layer0_prefill_fadd_32ns_32ns_32_4_full_dsp_1_ip.tcl"
source "D:/hls/rms0/rmsnorm_layer0_prefill_prj/solution1/syn/verilog/rmsnorm_layer0_prefill_fadd_32ns_32ns_32_4_no_dsp_1_ip.tcl"
source "D:/hls/rms0/rmsnorm_layer0_prefill_prj/solution1/syn/verilog/rmsnorm_layer0_prefill_fdiv_32ns_32ns_32_9_no_dsp_1_ip.tcl"
source "D:/hls/rms0/rmsnorm_layer0_prefill_prj/solution1/syn/verilog/rmsnorm_layer0_prefill_fmul_32ns_32ns_32_3_max_dsp_1_ip.tcl"
source "D:/hls/rms0/rmsnorm_layer0_prefill_prj/solution1/syn/verilog/rmsnorm_layer0_prefill_fsqrt_32ns_32ns_32_8_no_dsp_1_ip.tcl"
