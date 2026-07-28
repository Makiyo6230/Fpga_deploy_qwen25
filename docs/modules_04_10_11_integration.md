# Module 04/10/11 Integration Notes

This document records the integration of the 2026-07-27 BF16 source drop:

- `module/04_qkv_projection`
- `module/10_attention_out_proj`
- `module/11_residual_add`

The modules are added in the same style as `16_lm_head_optional`: keep the
existing Orin/PS runtime framework, add focused opcode payloads, use register
level PS-side IP drivers, and provide a Vivado Tcl script for incremental BD
integration.

## Important Data Contract

These three IPs now use BF16 little-endian wire tensors, matching the compact
RMSNorm-style runtime contract:

- Module 04 QKV: `x`, `Wq/Wk/Wv`, `bq/bk/bv`, `q/k/v` are all BF16.
- Module 10 Attention Output Projection: `x`, `weight`, `y` are BF16.
- Module 11 Residual Add: `residual`, `attention/update`, `output` are BF16.

The Orin runtime converts tensors to BF16 `uint16` little-endian bytes before
TCP transfer and converts BF16 outputs back to the original tensor dtype/device.
The HLS IPs compute internally with fp32 accumulation and round outputs back to
BF16.

## Runtime Opcodes

Existing opcodes are used:

```text
FPGA_OP_RUN_ADD                = 5
FPGA_OP_RUN_QKV_PROJECTION     = 11
FPGA_OP_RUN_ATTENTION_OUT_PROJ = 17
```

No new TCP server framework is introduced.

## PS Runtime Files

The maintained PS runtime now includes register-level wrappers:

```text
ps_runtime/src/op_qkv_projection.c
ps_runtime/src/op_attention_out_proj.c
ps_runtime/src/op_add.c
```

The dispatch layer is in:

```text
ps_runtime/src/fpga_runtime.c
```

The TCP buffer sizing and startup banner are in:

```text
ps_runtime/src/fpga_tcp_server.c
```

The platform config recognizes these base address macros when exported by
Vitis/xparameters:

```text
XPAR_XQKV_PROJ_0_S_AXI_CONTROL_BASEADDR
XPAR_XATTENTION_OUTPUT_PROJECTION_0_S_AXI_CONTROL_BASEADDR
XPAR_XATTENTION_RESIDUAL_ADD_0_S_AXI_CONTROL_BASEADDR
```

Fallback addresses used by the Vivado script are:

```text
qkv_proj_0                       0xA3000000
attention_output_projection_0    0xA4000000
attention_residual_add_0         0xA5000000
```

## Orin Runtime Files

Protocol packing lives in:

```text
orin_runtime/protocol.py
```

Raw client methods live in:

```text
orin_runtime/fpga_runtime_client.py
```

Tensor backends live in:

```text
orin_runtime/projection_backends.py
```

Model hooks are in:

```text
orin_runtime/qwen2_module_reference.py
```

Generation CLI integration is in:

```text
orin_runtime/qwen2_generate_fpga.py
```

Enable modules explicitly:

```bash
python -m qwen2_generate_fpga \
  --model-path /home/nvidia/models/Qwen2.5-0.5B-Instruct \
  --device cuda:0 \
  --dtype float16 \
  --fpga-host 192.168.8.190 \
  --fpga-port 50052 \
  --fpga-modules rmsnorm,kv_gqa,lm_head,qkv_projection,attention_out_proj,residual_add \
  --prefill-chunk-size 36 \
  --fpga-ping \
  --max-new-tokens 1
```

For bring-up, enable one new module at a time:

```bash
--fpga-modules rmsnorm,kv_gqa,lm_head,qkv_projection
--fpga-modules rmsnorm,kv_gqa,lm_head,attention_out_proj
--fpga-modules rmsnorm,kv_gqa,lm_head,residual_add
```

## Vivado Integration

Base project:

```text
D:/FPGA_PRO/rmsnorm_axu9egkv_gqa_lmhead/rmsnorm_axu9eg.xpr
```

Script:

```text
tools/add_modules_04_10_11_to_rms_kv_lmhead.tcl
```

If SwiGLU MLP should be integrated at the same time, use the combined script:

```text
tools/add_bf16_041011_swiglu_to_rms_kv_lmhead.tcl
```

It adds:

```text
qkv_proj_0
attention_output_projection_0
attention_residual_add_0
m041011_smartconnect_psddr
```

Control path:

```text
smartconnect_ctrl/M02_AXI -> qkv_proj_0/s_axi_control
smartconnect_ctrl/M03_AXI -> attention_output_projection_0/s_axi_control
smartconnect_ctrl/M04_AXI -> attention_residual_add_0/s_axi_control
```

Data path:

```text
qkv_proj_0/m_axi_gmem0..3
attention_output_projection_0/m_axi_gmem0..2
attention_residual_add_0/m_axi_gmem0..2
    -> m041011_smartconnect_psddr
    -> zynq_ultra_ps_e_0/S_AXI_HP3_FPD
    -> PS DDR
```

Run in Vivado Tcl Console:

```tcl
source D:/FPGA_PRO/rmsnorm_axu9egkv_gqa_lmhead/add_modules_04_10_11_to_rms_kv_lmhead.tcl
```

or from the repo:

```tcl
source D:/master/yan/LLM/code/Fpga_deploy_qwen25-github/tools/add_modules_04_10_11_to_rms_kv_lmhead.tcl
```

Combined 04/10/11 + SwiGLU run:

```tcl
source D:/master/yan/LLM/code/Fpga_deploy_qwen25-github/tools/add_bf16_041011_swiglu_to_rms_kv_lmhead.tcl
```

After the script:

```text
Validate Design
Generate Output Products
Run Synthesis
Generate Bitstream
Export XSA
Rebuild ps_runtime in Vitis
```

If the Zynq PS OOC run loses its synthesis wrapper after BD edits, rerun:

```tcl
source D:/FPGA_PRO/rmsnorm_axu9egkv_gqa_lmhead/repair_ps_ooc_after_lm_head.tcl
```

## Current Limits

- Batch size must be 1.
- Row count must be `1..36`.
- Wire format is BF16; this is half the payload size of the older fp32 draft.
- Module 04 requires Q/K/V biases. If the model has no bias tensors, Orin sends zeros.
- Weight caching is not implemented for 04/10 yet; every request sends weights.
- PS runtime C changes still need Vitis/BSP compile validation after the updated XSA is exported.
