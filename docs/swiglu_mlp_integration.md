# SwiGLU MLP 统一 Runtime 接入

本文记录模块 13 `swiglu_mlp` 从独立 raw TCP server 迁入
`orin_runtime` / `ps_runtime` 的接口。既有 RMSNorm、KV/GQA opcode、
payload 和执行路径不变。

## 状态

```text
HLS golden: 已验证
独立 raw Orin-PS-PL: 已上板验证
统一 OFQWNRQ1 adapter: 已完成并通过本地 mock smoke test
统一 runtime 上板: 待用包含 swiglu_mlp 的 XSA 复验
```

## 链路

```text
orin_runtime/qwen2_generate_fpga.py
  --fpga-modules swiglu_mlp
        |
        | OFQWNRQ1 / opcode=RUN_SWIGLU_MLP(19) / TCP 50052
        v
ps_runtime/src/fpga_tcp_server.c
        |
        v
ps_runtime/src/fpga_runtime.c
        |
        v
ps_runtime/src/op_swiglu_mlp.c
        |
        | register-level HLS AXI-Lite driver
        v
swiglu_mlp HLS IP
```

## Payload

所有整数为 little-endian `u32`。

请求 payload header 为 `<9I>`：

```text
layer_id
row_count
hidden_size
intermediate_size
input_bytes
gate_weight_bytes
up_weight_bytes
down_weight_bytes
flags (=0)
```

header 后依次为：

```text
input_fp16[row_count, 896]
optional gate_weight_fp16[4864, 896]
optional up_weight_fp16[4864, 896]
optional down_weight_fp16[896, 4864]
```

三组 weight bytes 必须全部为完整长度，或全部为 0。全部为 0 表示复用 PS
DDR 中同一 `layer_id` 的缓存权重。

响应 payload：

```text
u32 row_count
u32 output_bytes
fp32 output[row_count, 896]
```

## 固定硬件边界

当前 HLS IP 内部 `T=36`，因此：

```text
row_count = 1..36
不足 36：PS zero-pad，响应只返回有效 row
超过 36：Orin backend 切 tile
prefill：支持
decode：row_count=1
batch：仅支持 batch_size=1
```

权重缓存按 `layer_id` 管理。默认仅 offload layer 0，避免 24 层循环中反复
上传约 26 MB 权重；可用 `--fpga-swiglu-mlp-layers` 修改。

## Orin 命令

```bash
python -m orin_runtime.qwen2_generate_fpga \
  --model-path /home/nvidia/models/Qwen2.5-0.5B-Instruct \
  --device cuda:0 \
  --dtype float16 \
  --fpga-host 192.168.1.10 \
  --fpga-port 50052 \
  --fpga-modules swiglu_mlp \
  --fpga-swiglu-mlp-layers 0 \
  --fpga-swiglu-mlp-max-rows 36 \
  --prefill-chunk-size 36 \
  --fpga-ping
```

与已接入模块联跑：

```bash
--fpga-modules rmsnorm,kv_gqa,swiglu_mlp
```

## Vitis 接入

保留板级工程已有 `main.c` 和 platform 文件，把维护中的
`ps_runtime/include/*.h`、`ps_runtime/src/*.c` 加入 app。当前维护版
`op_swiglu_mlp.c` 不依赖 HLS 生成的 `xswiglu_mlp` C driver，而是和
RMSNorm、LM Head、Module04/10/11 一样，直接按 HLS register map 写
AXI-Lite 控制寄存器。

TCP RX 静态 buffer 会扩大到约 26.3 MB，以容纳首次完整权重请求；请确认
linker script 的 DDR region 足够。

## 验证

manifest：

```bash
python tools/validate_ip_manifest.py pl_ips/swiglu_mlp.yaml
```

本地协议：

```bash
python tools/qwen_runtime_rpc_server.py --host 127.0.0.1 --port 50052
python tools/test_runtime_swiglu_mlp.py --host 127.0.0.1 --port 50052
```

HLS golden：

```powershell
powershell -ExecutionPolicy Bypass -File module/13_swiglu_mlp/hls/run_golden_check.ps1
```

板端成功启动时应打印：

```text
Supported opcodes: PING, RUN_RMSNORM, RUN_KV_CACHE_UPDATE, ..., RUN_SWIGLU_MLP
```

## Vivado 联合脚本

从 RMSNorm + KV/GQA + LM Head 基础工程继续加入 BF16 Module04/10/11 和
SwiGLU MLP：

```tcl
source D:/master/yan/LLM/code/Fpga_deploy_qwen25-github/tools/add_bf16_041011_swiglu_to_rms_kv_lmhead.tcl
```

或者使用复制到工程目录的同名脚本：

```tcl
source D:/FPGA_PRO/rmsnorm_axu9egkv_gqa_lmhead/add_bf16_041011_swiglu_to_rms_kv_lmhead.tcl
```

新增控制地址：

```text
qkv_proj_0                       0xA3000000
attention_output_projection_0    0xA4000000
attention_residual_add_0         0xA5000000
swiglu_mlp_0                     0xA6000000
```
