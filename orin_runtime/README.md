# Orin 端推理运行时 (orin_runtime)

本目录为运行在 NVIDIA Jetson Orin 上的 Python 运行时客户端，提供与 FPGA PS 端推理调度器的高速交互接口。

---

## 运行模式分类

运行时提供两条并行入口，分别对应不同的工程阶段：

### 模式一：PS 中心化端到端高层推理 (推荐 / 主线部署)
- **核心入口**: `orin_runtime/ps_single_request_generate.py`
- **特点**: Orin 仅发送控制命令与 Prompt Token ID，中间 24 层推理循环、激活值与 KV Cache 完全驻留板端，热路径无网络张量开销。
- **前置条件**: 确保 SD 卡模型权重已 Preload 完毕（`all_preloaded=1`）。

**测试命令示例**:
```bash
# 激活环境
source /home/nvidia/venvs/qwen25/bin/activate

# 1. 启动端到端生成 (推荐使用 PL KV Direct 链路)
python -m orin_runtime.ps_single_request_generate \
  --model-path /home/nvidia/models/Qwen2.5-0.5B-Instruct \
  --prompt "9月8日周几？" \
  --fpga-host 192.168.8.190 \
  --fpga-port 50052 \
  --fpga-timeout 1800 \
  --max-new-tokens 8 \
  --fpga-ping \
  --debug-trace \
  --output-json ps_generate_perf_plkv.json
```

---

### 模式二：旧版逐算子 RPC 验证模式 (Golden 对比参考)
- **核心入口**: `orin_runtime/qwen2_generate_fpga.py`
- **特点**: Orin 主导 24 层循环，通过 TCP 单独调用 FPGA 上的单算子（`rmsnorm`, `kv_gqa`, `layer_tail` 等），中间张量回传 Orin。仅作为新调度器精度漂移时的定位基准，不建议用于生产推理。

**测试命令示例**:
```bash
python -m orin_runtime.qwen2_generate_fpga \
  --model-path /home/nvidia/models/Qwen2.5-0.5B-Instruct \
  --device cuda:0 \
  --dtype float16 \
  --fpga-host 192.168.8.190 \
  --fpga-port 50052 \
  --fpga-modules rmsnorm,kv_gqa \
  --fpga-ping
```

---

## 核心文件职责

| 文件名 | 职责 |
|---|---|
| `ps_single_request_generate.py` | PS 单请求端到端生成入口 (Tokenizer + 生成控制 + 解码输出) |
| `fpga_runtime_client.py` | 底层 TCP 客户端连接、二进制协议封包/解包与 Preload 触发 |
| `protocol.py` | 统一的通信帧格式、Opcode 与 Payload 解析器 |
| `layer_tail_backend.py` | Layer-tail 子图调用包装 |
| `qwen_layer_backend.py` | 单层 Full Layer 调试封装 |
| `*_backend.py` | 单算子 RPC 封装库 (RMSNorm, SwiGLU, QKV, KV GQA 等) |
| `qwen2_module_reference.py` | PyTorch 纯软件 Golden 算子实现，用于本地精度对齐 |
