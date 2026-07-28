# Fpga_deploy_qwen25

Framework for deploying selected Qwen2.5 modules from Orin to a Zynq
UltraScale+ MPSoC FPGA runtime.

Maintained runtime path:

```text
Orin Python
  -> OFQWNRQ1/OFQWNRP1 TCP protocol
  -> ps_runtime/src/fpga_tcp_server.c
  -> ps_runtime/src/fpga_runtime.c
  -> ps_runtime/src/op_rmsnorm.c
  -> ps_runtime/src/op_kv_cache.c
  -> ps_runtime/src/op_lm_head.c
  -> ps_runtime/src/op_qkv_projection.c
  -> ps_runtime/src/op_attention_out_proj.c
  -> ps_runtime/src/op_add.c
  -> ps_runtime/src/op_swiglu_mlp.c
  -> PL IP
```

Supported FPGA modules:

```text
rmsnorm
kv_gqa
lm_head
qkv_projection
attention_out_proj
residual_add
swiglu_mlp
```

Supported opcodes:

```text
PING
RUN_RMSNORM
RUN_KV_CACHE_UPDATE
RUN_LM_HEAD
RUN_QKV_PROJECTION
RUN_ATTENTION_OUT_PROJ
RUN_ADD
RUN_SWIGLU_MLP
```

Example Orin command:

```text
python -m orin_runtime.qwen2_generate_fpga \
  --model-path /home/nvidia/models/Qwen2.5-0.5B-Instruct \
  --device cuda:0 \
  --dtype float16 \
  --fpga-host 192.168.1.10 \
  --fpga-port 50052 \
  --fpga-modules rmsnorm,kv_gqa,lm_head \
  --fpga-ping
```

Full multi-module bring-up example:

```text
python -m orin_runtime.qwen2_generate_fpga \
  --model-path /home/nvidia/models/Qwen2.5-0.5B-Instruct \
  --device cuda:0 \
  --dtype float16 \
  --fpga-host 192.168.8.190 \
  --fpga-port 50052 \
  --fpga-modules rmsnorm,kv_gqa,lm_head,qkv_projection,attention_out_proj,residual_add,swiglu_mlp \
  --fpga-swiglu-mlp-layers all \
  --fpga-swiglu-mlp-max-rows 36 \
  --prefill-chunk-size 36 \
  --fpga-ping \
  --fpga-timeout 600 \
  --max-new-tokens 1
```

Current board-verified Vitis workspace:

```text
D:\FPGA_PRO\llme_workspace
```

The reusable PS runtime files in this repository have been synchronized from:

```text
D:\FPGA_PRO\llme_workspace\qwen25_hw\src
```

Only maintained runtime `.c/.h` files are tracked here. Vitis-generated platform
files, BSP output, build directories, bitstreams, and XSA files should stay in
the local Vitis/Vivado workspace.

Board smoke test:

```text
python tools/test_runtime_rms_kv_gqa_chain.py --host 192.168.1.10 --port 50052
```

Legacy bring-up and raw RMSNorm server paths have been removed. New modules
should integrate through `ps_runtime/src/fpga_runtime.c` and focused operator
wrappers under `ps_runtime/src/`.

LM Head integration notes:

```text
docs/lm_head_integration.md
tools/add_lm_head_to_rmsnorm_axu9egkv_gqa.tcl
tools/create_qwen25_rms_kv_lm_head_bd.tcl
module/16_lm_head_optional/
```

Module 04/10/11 integration notes:

```text
docs/modules_04_10_11_integration.md
tools/add_modules_04_10_11_to_rms_kv_lmhead.tcl
module/04_qkv_projection/
module/10_attention_out_proj/
module/11_residual_add/
```

SwiGLU MLP and full combined Vivado integration:

```text
docs/swiglu_mlp_integration.md
docs/full_module_integration_bf16_041011_swiglu.md
tools/add_bf16_041011_swiglu_to_rms_kv_lmhead.tcl
module/13_swiglu_mlp/
```

Current stage summary:

```text
docs/current_stage_summary_20260728.md
```
