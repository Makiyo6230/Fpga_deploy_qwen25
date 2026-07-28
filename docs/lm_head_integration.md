# LM Head Integration

本文说明 `module/16_lm_head_optional` 如何按当前通用框架接入
`orin_runtime`、`ps_runtime`，以及如何和 RMSNorm、KV/GQA DDR 放进同一个
Vivado Block Design。

## 当前状态

已接入通用 runtime 的内容：

```text
Orin qwen2_generate_fpga.py
  -> qwen2_module_reference.lm_head()
  -> FpgaLmHeadBackend
  -> OFQWNRQ1/RUN_LM_HEAD
  -> ps_runtime/src/fpga_runtime.c
  -> ps_runtime/src/op_lm_head.c
  -> lm_head_argmax HLS IP
```

保持不变的框架：

```text
TCP port      50052
request magic OFQWNRQ1
response magic OFQWNRP1
runtime entry ps_runtime/src/fpga_tcp_server.c
dispatch      ps_runtime/src/fpga_runtime.c
```

没有继续使用模块自带的独立 `LMH1:19016` server。`LMH1` 文件仍保留在
`module/16_lm_head_optional/orin_backend`，用于单模块历史验证和对照。

## Tensor Contract

LM Head IP 固定面向 Qwen2.5-0.5B：

```text
hidden         [896]          fp16 little-endian
weight         [151936, 896]  fp16 little-endian
history_bitmap [4748]         uint32 little-endian, optional
raw_logits     [151936]       fp16 little-endian, optional
selected_token scalar         uint32 register
selected_score scalar         fp32 register bits
```

当前 Orin backend 默认关闭 repetition penalty，并请求完整 raw logits。这样
原有 Python greedy 流程仍然走：

```text
logits = lm_head(hidden_states, embed_tokens.weight)
next_token = argmax(logits[:, -1, :])
```

## RUN_LM_HEAD Payload

`RUN_LM_HEAD = 20` 下面再分三个子命令：

```text
0 QUERY_STATUS
1 LOAD_WEIGHT
2 RUN_TOKEN
```

request payload header，little-endian：

```text
u32 command
u32 flags
u32 hidden_size
u32 vocab_size
u32 repetition_penalty_bits
u32 history_words
u32 data0_bytes
u32 data1_bytes
u64 weight_total_bytes
u64 weight_offset
```

response payload header：

```text
u32 status
u32 selected_token
u32 selected_score_bits
u32 logits_bytes
u32 hidden_size
u32 vocab_size
u64 weight_bytes
optional fp16 raw_logits[vocab_size]
```

Flags：

```text
bit 0 ENABLE_REPETITION_PENALTY
bit 1 WANT_LOGITS
bit 2 FIRST_CHUNK
bit 3 LAST_CHUNK
```

Module status：

```text
0 OK
1 NOT_READY
2 ERROR
```

## PS Runtime 接入点

新增/修改：

```text
ps_runtime/include/op_lm_head.h
ps_runtime/src/op_lm_head.c
ps_runtime/src/fpga_runtime.c
ps_runtime/src/fpga_tcp_server.c
ps_runtime/include/fpga_platform_config.h
```

`op_lm_head.c` 使用寄存器级访问，不依赖 HLS 生成 driver。寄存器来自
`module/16_lm_head_optional/ip_repo/lm_head_argmax/drivers/.../xlm_head_argmax_hw.h`：

```text
0x10 hidden
0x1c weight
0x28 history_bitmap
0x34 raw_logits
0x40 hidden_size
0x48 vocab_size
0x50 write_logits
0x58 enable_repetition_penalty
0x60 repetition_penalty
0x68 selected_token
0x6c selected_token valid
0x78 selected_score
0x7c selected_score valid
```

`lm_head` 权重大小约 272MB，不能放进原有 `fpga_buffer_pool_t.weights`
的 64MB buffer。因此 `op_lm_head.c` 维护独立持久权重区，`LOAD_WEIGHT`
分块写入。第一版用静态 BSS 存储，后续量产可改成 linker script NOLOAD DDR
区，和单模块 `vitis_ps/src/lmh_buffers.h` 的做法一致。

## Orin Runtime 接入点

新增/修改：

```text
orin_runtime/protocol.py
orin_runtime/fpga_runtime_client.py
orin_runtime/lm_head_backend.py
orin_runtime/qwen2_module_reference.py
orin_runtime/qwen2_generate_fpga.py
```

启用方式：

```bash
python -m orin_runtime.qwen2_generate_fpga \
  --model-path /home/nvidia/models/Qwen2.5-0.5B-Instruct \
  --device cuda:0 \
  --dtype float16 \
  --fpga-host 192.168.8.190 \
  --fpga-port 50052 \
  --fpga-modules rmsnorm,kv_gqa,lm_head \
  --prefill-chunk-size 36 \
  --fpga-ping \
  --max-new-tokens 1
```

第一次启用 `lm_head` 时，Orin 会上传 `model.embed_tokens.weight`：

```text
151936 * 896 * 2 = 272269312 bytes
```

默认每块：

```text
--fpga-lm-head-weight-chunk-bytes 4194304
```

板卡不重启且权重状态仍有效时，backend 会通过 `QUERY_STATUS` 发现权重已在
板端，跳过重复上传。若需要强制重新上传：

```text
--fpga-lm-head-force-weight-reload
```

## Vivado 联合连接脚本

推荐路线是以已经验证过的 RMSNorm + KV/GQA 工程为母工程继续加模块：

```text
D:\FPGA_PRO\rmsnorm_axu9egkv_gqa
```

增量脚本：

```text
tools/add_lm_head_to_rmsnorm_axu9egkv_gqa.tcl
D:\FPGA_PRO\rmsnorm_axu9egkv_gqa\add_lm_head_optional.tcl
```

这个脚本会打开现有工程：

```text
D:\FPGA_PRO\rmsnorm_axu9egkv_gqa\rmsnorm_axu9eg.xpr
```

并只新增 LM Head：

```text
smartconnect_ctrl/M01_AXI -> lm_head_argmax_0/s_axi_control

lm_head_argmax_0/m_axi_gmem_hidden
lm_head_argmax_0/m_axi_gmem_weight
lm_head_argmax_0/m_axi_gmem_history
lm_head_argmax_0/m_axi_gmem_logits
  -> lmhead_smartconnect_psddr
  -> zynq_ultra_ps_e_0/S_AXI_HP2_FPD
```

也就是说：

```text
RMSNorm 原来的 smartconnect_mem / HP0 不动
KV/GQA 原来的 HPM1 / HP1 / PL DDR4 MIG 不动
LM Head 新增 HP2 访问 PS DDR
```

运行方式：

```powershell
D:/Xilinx/Vivado/2021.1/bin/vivado.bat `
  -mode batch `
  -source D:/master/yan/LLM/code/Fpga_deploy_qwen25-github/tools/add_lm_head_to_rmsnorm_axu9egkv_gqa.tcl
```

或者打开工程和 BD 后，在 Vivado Tcl Console 中：

```tcl
source D:/FPGA_PRO/rmsnorm_axu9egkv_gqa/add_lm_head_optional.tcl
```

默认 LM Head IP repo：

```text
D:\master\yan\LLM\code\Fpga_deploy_qwen25-github\module\16_lm_head_optional\ip_repo\lm_head_argmax
```

如果 IP repo 在别处，运行前设置：

```powershell
$env:LM_HEAD_IP_REPO = "D:/path/to/lm_head_argmax"
```

母工程中 RMSNorm 很可能已经占用 `0xA0000000`，所以增量脚本默认给
LM Head 分配：

```text
lm_head_argmax_0/s_axi_control = 0xA2000000
```

PS runtime 正常会从 Vitis 生成的 `xparameters.h` 读取实际地址：

```text
XPAR_XLM_HEAD_ARGMAX_0_S_AXI_CONTROL_BASEADDR
```

因此不要手写假地址；如果你临时手工覆盖宏，必须和 Address Editor 保持一致。

另一个脚本是从零新建联合工程的模板：

```text
tools/create_qwen25_rms_kv_lm_head_bd.tcl
```

它运行前需要准备三个 IP repository：

```text
RMSNorm exported IP repo
KV/GQA DDR exported IP repo
module/16_lm_head_optional/ip_repo/lm_head_argmax
```

PowerShell 示例：

```powershell
$env:RMSNORM_IP_REPO = "D:/path/to/rmsnorm/ip_repo"
$env:KV_GQA_IP_REPO  = "D:/path/to/kv_gqa/ip_repo"
$env:LM_HEAD_IP_REPO = "D:/master/yan/LLM/code/Fpga_deploy_qwen25-github/module/16_lm_head_optional/ip_repo/lm_head_argmax"

D:/Xilinx/Vivado/2021.1/bin/vivado.bat `
  -mode batch `
  -source D:/master/yan/LLM/code/Fpga_deploy_qwen25-github/tools/create_qwen25_rms_kv_lm_head_bd.tcl
```

如果 RMSNorm/KV IP 的 VLNV 不能被默认 pattern 匹配，增加：

```powershell
$env:RMSNORM_IP_VLNV = "xilinx.com:hls:rmsnorm_layer0_prefill:*"
$env:KV_GQA_IP_VLNV  = "xilinx.com:hls:qwen_kv_gqa_ddr:*"
```

脚本生成的目标拓扑：

```text
PS M_AXI_HPM0_FPD
  -> qwen25_ctrl_smc
  -> rmsnorm_0/s_axi_control
  -> kv_gqa_ddr_0/s_axi_control
  -> kv_gqa_ddr_0/s_axi_control_r, if present
  -> lm_head_argmax_0/s_axi_control

rmsnorm_0/m_axi*
kv_gqa_ddr_0/m_axi*
lm_head_argmax_0/m_axi*
  -> qwen25_mem_smc
  -> PS S_AXI_HP0_FPD
  -> DDR
```

建议控制地址：

```text
lm_head_argmax_0/s_axi_control = 0xA0000000
rmsnorm_0/s_axi_control        = 0xA1000000
kv_gqa_ddr_0/s_axi_control     = 0xB0000000
kv_gqa_ddr_0/s_axi_control_r   = 0xB0010000
```

脚本执行后仍需在 Vivado 中检查：

```text
1. Zynq PS DDR/MIO/PHY 是否符合具体板卡。
2. Address Editor 中每个 control base 是否和 ps_runtime 一致。
3. 所有 HLS m_axi 是否能访问 DDR。
4. Validate Design 是否通过。
5. Generate Output Products / Synthesis / Implementation / Bitstream。
6. Export Hardware XSA 后重新编译 ps_runtime ELF。
```

## 注意事项

当前 `lm_head_argmax` 每次只处理一个 hidden vector。若 prefill 阶段传入
`[1, 36, 896]`，Orin backend 会拆成 36 次 `RUN_TOKEN` 并堆叠 logits，以保持
原模型接口不变。功能正确，但不是性能最优。

当前 backend 默认要求完整 logits，因为原推理代码仍在 Orin 上做
`greedy_next_token(logits)`。后续如果要进一步加速，可以把 selected token 直接
接入生成流程，避免每步回传 303872 bytes logits。

当前 repetition penalty 默认关闭。若未来要复现 `transformers.generate()` 的
processed scores，需要在 Orin 端维护 history bitmap，并设置
`ENABLE_REPETITION_PENALTY`。
