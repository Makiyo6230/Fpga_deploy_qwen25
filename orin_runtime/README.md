# Orin 侧运行时

这是 Orin 侧完整推理入口和 FPGA backend 框架，用于运行 Qwen2.5 主流程，并按参数把部分模块替换成 Zynq PS/PL 上的 FPGA 算子。

## 文件职责

```text
qwen2_generate_fpga.py      完整 Qwen2.5 prefill/decode greedy 推理入口。
qwen2_module_reference.py   纯 PyTorch 模块级 reference，实现 RMSNorm、QKV、RoPE、Attention、MLP 等。
manual_prefill_decode_hf.py Transformers AutoModel baseline，用来对照完整 prefill/decode 行为。
fpga_runtime_client.py      Orin 到 Zynq PS 的 TCP 客户端。
protocol.py                 Orin/PS 二进制协议和 opcode。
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

当前已经有 `rmsnorm` backend 接口。PS runtime 和 RMSNorm IP 真实跑通后，可以这样把所有 RMSNorm 调到 FPGA：

```text
python -m orin_runtime.qwen2_generate_fpga \
  --model-path /home/nvidia/models/Qwen2.5-0.5B-Instruct \
  --device cuda:0 \
  --dtype float16 \
  --fpga-host 192.168.1.10 \
  --fpga-port 50052 \
  --fpga-modules rmsnorm \
  --fpga-ping
```

`--fpga-modules none` 表示全部走 PyTorch。后续 QKV、RoPE、Softmax、SwiGLU MLP 等 backend 完成后，再扩展这个参数。

## 运行分工

```text
Orin Python:
  tokenizer / chat template / 权重加载 / prefill-decode 主循环 / KV cache / backend 选择

Zynq PS:
  TCP server / DDR buffer / cache flush-invalidate / AXI-Lite 控制 PL IP

Zynq PL:
  HLS IP 算子计算
```
