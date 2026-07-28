# BF16 04/10/11 + SwiGLU MLP 联合接入说明

本文说明如何在已有 RMSNorm + KV/GQA + LM Head 基础工程上，继续加入：

```text
04_qkv_projection
10_attention_out_proj
11_residual_add
13_swiglu_mlp
```

基础 Vivado 工程：

```text
D:/FPGA_PRO/rmsnorm_axu9egkv_gqa_lmhead/rmsnorm_axu9eg.xpr
```

仓库路径：

```text
D:/master/yan/LLM/code/Fpga_deploy_qwen25-github
```

## 数据格式

04/10/11 已更新为 BF16 little-endian wire：

```text
04 QKV:              input/weight/bias/output = bf16_uint16_le
10 Attention Out:    input/weight/output      = bf16_uint16_le
11 Residual Add:     residual/update/output   = bf16_uint16_le
```

SwiGLU MLP 保持当前 HLS 合约：

```text
input/weights = fp16 little-endian
output        = fp32 little-endian
```

这不会破坏当前 runtime 框架，因为每个 opcode 有自己的 payload 格式；
Orin 侧 backend 负责 tensor dtype 转 wire dtype，PS 侧 dispatch 只按
opcode 解析对应 payload。

## Vivado 一键接线

在 Vivado Tcl Console 执行：

```tcl
source D:/FPGA_PRO/rmsnorm_axu9egkv_gqa_lmhead/add_bf16_041011_swiglu_to_rms_kv_lmhead.tcl
```

或者执行仓库内脚本：

```tcl
source D:/master/yan/LLM/code/Fpga_deploy_qwen25-github/tools/add_bf16_041011_swiglu_to_rms_kv_lmhead.tcl
```

脚本会：

```text
1. 打开/使用 D:/FPGA_PRO/rmsnorm_axu9egkv_gqa_lmhead/rmsnorm_axu9eg.xpr
2. 加入 04/10/11/SwiGLU 的 IP repo
3. 创建 qkv_proj_0、attention_output_projection_0、attention_residual_add_0、swiglu_mlp_0
4. 复用 smartconnect_ctrl 作为 AXI-Lite 控制通路
5. 创建或复用 m041011_smartconnect_psddr 作为数据通路
6. 将 14 个 m_axi 口汇入 zynq_ultra_ps_e_0/S_AXI_HP3_FPD
7. 统一接 pl_clk0 和 proc_sys_reset_0/peripheral_aresetn
8. 分配控制寄存器地址
9. validate_bd_design、save_bd_design、generate_target all
```

控制地址：

```text
qkv_proj_0                       0xA3000000
attention_output_projection_0    0xA4000000
attention_residual_add_0         0xA5000000
swiglu_mlp_0                     0xA6000000
```

数据通路：

```text
qkv_proj_0/m_axi_gmem0..3
attention_output_projection_0/m_axi_gmem0..2
attention_residual_add_0/m_axi_gmem0..2
swiglu_mlp_0/m_axi_gmem0..3
    -> m041011_smartconnect_psddr
    -> zynq_ultra_ps_e_0/S_AXI_HP3_FPD
    -> PS DDR
```

如果基础工程已经跑过旧的 04/10/11 脚本，联合脚本会优先复用
`m041011_smartconnect_psddr`，并把 `NUM_SI` 扩展到 14。

## Vivado 后续操作

脚本完成后继续：

```text
Validate Design
Generate Output Products
Run Synthesis
Run Implementation
Generate Bitstream
Export Hardware XSA, include bitstream
```

如果 Zynq PS OOC wrapper 在 BD 编辑后报错，可按已有修复脚本处理：

```tcl
source D:/FPGA_PRO/rmsnorm_axu9egkv_gqa_lmhead/repair_ps_ooc_after_lm_head.tcl
```

## Vitis / PS Runtime

更新 XSA 后，Vitis app 需要同步仓库中的：

```text
ps_runtime/include/*.h
ps_runtime/src/*.c
```

重点新增/修改文件：

```text
ps_runtime/src/op_swiglu_mlp.c
ps_runtime/include/op_swiglu_mlp.h
ps_runtime/src/fpga_runtime.c
ps_runtime/src/fpga_tcp_server.c
ps_runtime/include/fpga_platform_config.h
```

板端启动 banner 应包含：

```text
RUN_QKV_PROJECTION
RUN_ATTENTION_OUT_PROJ
RUN_ADD
RUN_SWIGLU_MLP
```

并显示：

```text
Default Module04/10/11 TCP rows<=36, hidden=896, bf16 wire
Default SwiGLU MLP TCP rows<=36, hidden=896, intermediate=4864
```

## Orin 联跑命令

先建议只开少量模块 smoke test，再逐步加满。

04/10/11 BF16 联跑：

```bash
python -m orin_runtime.qwen2_generate_fpga \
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

加入 SwiGLU MLP，默认只 offload layer 0：

```bash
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
  --max-new-tokens 1
```



```bash
python -m orin_runtime.qwen2_generate_fpga \
  --model-path /home/nvidia/models/Qwen2.5-0.5B-Instruct \
  --device cuda:0 \
  --dtype float16 \
  --fpga-host 192.168.8.190 \
  --fpga-port 50052 \
 --fpga-modules kv_gqa,lm_head,qkv_projection,attention_out_proj,residual_add,swiglu_mlp \
  --fpga-swiglu-mlp-layers all \
  --fpga-swiglu-mlp-max-rows 36 \
  --prefill-chunk-size 36 \
  --fpga-ping \
  --max-new-tokens 1
```







要尝试所有层：

```bash
--fpga-swiglu-mlp-layers all
```

注意：SwiGLU 三组权重每层约 26 MB。全部 24 层 offload 会频繁上传权重，
先用 layer 0 smoke test 更稳。

## Smoke Test

这里的 smoke test 是“冒烟测试”：不追求覆盖所有精度和性能，只验证最关键
链路没有明显断掉。例如：

```text
Orin 能连上 PS TCP server
opcode 能被识别
payload 长度能被解析
PS 能启动对应 IP
返回包能被 Orin 解开
模型能继续跑出 1 个 token
```

推荐顺序：

```bash
python tools/test_runtime_rms_kv_gqa_chain.py --host 192.168.8.190 --port 50052
python tools/test_runtime_swiglu_mlp.py --host 192.168.8.190 --port 50052
```

然后跑 `qwen2_generate_fpga` 的 `--max-new-tokens 1`。

## 维护原则

不要改 `orin_runtime` 和 `ps_runtime` 的主框架来迁就单个模块。新增模块按
现有分层接入：

```text
module/<id_name>/              保存 HLS/IP/manifest
pl_ips/<name>.yaml             保存 IP 地址/接口描述
orin_runtime/*_backend.py      Orin tensor <-> wire payload
orin_runtime/protocol.py       opcode payload pack/unpack
ps_runtime/src/op_<name>.c     寄存器级 IP wrapper
ps_runtime/src/fpga_runtime.c  opcode dispatch
tools/add_*.tcl                Vivado BD 增量接线
docs/*.md                      操作文档
```
