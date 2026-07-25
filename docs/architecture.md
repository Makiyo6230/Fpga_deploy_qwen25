# 系统架构

## 整体视图

```text
Orin Qwen Runtime
  |
  | TCP 二进制协议
  v
Zynq PS Runtime
  - 请求解析
  - DDR buffer 管理
  - 算子调度
  - HLS IP 寄存器控制
  |
  | AXI-Lite 控制通道 + AXI HP/HPC DDR 数据通道
  v
Zynq PL IP Library
  - RMSNorm
  - Linear / QKV Projection
  - RoPE / KV Cache / GQA Repeat
  - QK Softmax / Attention Value / Attention Out Projection
  - SwiGLU MLP
  - Residual Add
```

## 控制通道

```text
PS A53 CPU -> AXI-Lite -> HLS IP control registers
```

PS runtime 负责写入输入输出地址、shape 参数、标量参数和 `ap_start`，然后等待 `ap_done`。

## 数据通道

```text
PS DDR <-> AXI HP/HPC <-> HLS IP m_axi ports
```

每个算子的输出保存在 DDR 中，下一个算子通过 DDR 地址继续读取。这样可以避免每个小算子都和 Orin 做一次 TCP 往返。

## 推荐演进路线

1. 单算子请求：`RUN_RMSNORM`。
2. 单算子扩展：`RUN_LINEAR`、`RUN_QKV_PROJECTION`、`RUN_ROPE`、`RUN_QK_SOFTMAX`、`RUN_SWIGLU_MLP` 等。
3. 子图串联：PS 在一次请求内依次调用 attention 子图或 MLP 子图。
4. 单层请求：`RUN_QWEN_LAYER`。
5. Decode 请求：`RUN_DECODE_ONE_TOKEN`。
6. Prefill 请求：`RUN_PREFILL_BLOCK`。

## 设计原则

一开始不要把所有 IP 都硬连成 AXI-Stream 流水线。先用 PS 调度和 DDR buffer 串起来，等热点路径稳定后再融合。

部署和烧录流程见 `docs/deployment_and_programming.md`。
