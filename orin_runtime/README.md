# Orin 侧运行时

这是 Orin 侧完整推理入口和 FPGA backend 框架，用于运行 Qwen2.5 主流程，并按参数把部分模块替换成 Zynq PS/PL 上的 FPGA 算子。

## 文件职责

```text
qwen2_generate_fpga.py      完整 Qwen2.5 prefill/decode greedy 推理入口。
qwen2_module_reference.py   纯 PyTorch 模块级 reference，实现 RMSNorm、QKV、RoPE、Attention、MLP 等。
manual_prefill_decode_hf.py Transformers AutoModel baseline，用来对照完整 prefill/decode 行为。
fpga_runtime_client.py      Orin 到 Zynq PS 的 TCP 客户端。
protocol.py                 Orin/PS 二进制协议和 opcode。
kv_gqa_backend.py           KV cache update + GQA repeat FPGA backend。
rmsnorm_backend.py          RMSNorm FPGA backend 示例。
```

## 纯 PyTorch 跑完整推理

不指定 FPGA 模块时，`qwen2_generate_fpga.py` 会完整执行 tokenizer、prefill、decode、KV cache、final RMSNorm、lm_head 和 greedy token：

```text
python -m orin_runtime.qwen2_generate_fpga \
  --model-path /home/nvidia/models/Qwen2.5-0.5B-Instruct \
  --device cuda:0 \
  --dtype float16 \
  --max-new-tokens 8
```

## 用 FPGA 替换指定模块

当前已经有 `rmsnorm` 和 `kv_gqa` backend 接口。默认连接通用
`OFQWNRQ1/OFQWNRP1` runtime server。RMSNorm 使用 `RUN_RMSNORM`，KV/GQA 使用
`RUN_KV_CACHE_UPDATE`：

```text
python -m orin_runtime.qwen2_generate_fpga \
  --model-path /home/nvidia/models/Qwen2.5-0.5B-Instruct \
  --device cuda:0 \
  --dtype float16 \
  --fpga-host 192.168.1.10 \
  --fpga-port 50052 \
  --fpga-modules rmsnorm,kv_gqa \
  --prefill-chunk-size 36 \
  --fpga-ping
```

`--fpga-ping` 会发送 runtime `PING` 请求，用来确认 TCP 和通用 server 可用。

当前 `ps_runtime/qwen_runtime_server/echo.c` server 通过 `op_rmsnorm_legacy.*`
wrapper 复用 legacy RMSNorm IP，因此限制为：

```text
hidden_size = 896
row_count <= 36
protocol = OFQWNRQ1/OFQWNRP1
opcode   = RUN_RMSNORM
```

如果 prompt 超过 36 token，可以先加：

```text
--prefill-chunk-size 36
```

KV/GQA backend 会在每层 RoPE 后把 `[1, 2, T, 64]` 的 K/V BF16 数据镜像到板端
PL DDR，长 prefill 会按 `--fpga-kv-gqa-max-update-tokens` 切块，默认 64。当前
attention 仍使用 Orin 本地 PyTorch KV cache，因此这是端到端传输、PL DDR 地址和
GQA repeat 的 bring-up 路径，不改变模型语义。

`--fpga-modules none` 表示全部走 PyTorch。后续 QKV、RoPE、Softmax、SwiGLU MLP 等 backend 完成后，再扩展这个参数。

如果板端仍运行旧 `ps_runtime/rmsnorm_raw_server/echo.c`，则加：

```text
--fpga-runtime-protocol raw-rmsnorm
```

如果板端仍运行旧 raw KV/GQA server，则加：

```text
--fpga-kv-gqa-protocol raw-kv-gqa --fpga-kv-gqa-port 50053
```

## 运行分工

```text
Orin Python:
  tokenizer / chat template / 权重加载 / prefill-decode 主循环 / KV cache / backend 选择

Zynq PS:
  TCP server / DDR buffer / cache flush-invalidate / AXI-Lite 控制 PL IP

Zynq PL:
  HLS IP 算子计算
```
