# Qwen2.5-0.5B 模块拆分与框架映射

本文根据 `Qwen2.5-0.5B_FPGA模块拆分与验证指南.md`，把 Python 推理拆分出的模块映射到当前部署框架中。它的作用是规定后续同学交付 HLS IP 时应该接入哪里。

## 固定模型参数

当前目标模型是 `Qwen2.5-0.5B-Instruct`：

```text
层数 L = 24
hidden_size H = 896
intermediate_size I = 4864
attention heads A = 14
KV heads K = 2
head_dim D = 64
GQA repeat = 7
vocab_size V = 151936
RMSNorm eps = 1e-6
权重 dtype = BF16
```

这些参数已经写入 `configs/model_qwen25_0p5b.yaml`。PS 侧 wrapper 和 HLS IP manifest 必须优先和这份配置保持一致。

## Orin / PS / PL 分工

| 模块 | Python 拆分名称                                        | 当前建议位置                | 框架入口                                                         |
| ---- | ------------------------------------------------------ | --------------------------- | ---------------------------------------------------------------- |
| 0    | Tokenizer、chat template、position_ids、attention_mask | Orin                        | `orin_runtime/`，不进 FPGA                                     |
| 1    | Token Embedding                                        | Orin 优先，PL 可选          | `op_embedding.*` / `FPGA_OP_RUN_EMBEDDING`                   |
| 2    | Transformer block 边界调度                             | PS 调度，Orin 发请求        | `FPGA_OP_RUN_QWEN_LAYER`                                       |
| 3    | Attention 前 RMSNorm                                   | PL                          | `op_rmsnorm.*` / `FPGA_OP_RUN_RMSNORM`                       |
| 4    | Q/K/V Linear Projection                                | PL                          | `op_qkv_projection.*` / `FPGA_OP_RUN_QKV_PROJECTION`         |
| 5    | Reshape Head + RoPE                                    | PL 或 PS+PL                 | `op_rope.*` / `FPGA_OP_RUN_ROPE`                             |
| 6    | KV Cache Update                                        | PS 管 DDR，PL 可做搬移/变换 | `op_kv_cache.*` / `FPGA_OP_RUN_KV_CACHE_UPDATE`              |
| 7    | GQA Repeat                                             | PL                          | `op_gqa_repeat.*` / `FPGA_OP_RUN_GQA_REPEAT`                 |
| 8    | QK MatMul + Scale + Mask + Softmax                     | PL                          | `op_qk_softmax.*` / `FPGA_OP_RUN_QK_SOFTMAX`                 |
| 9    | Attention Weighted Value Sum                           | PL                          | `op_attention_value.*` / `FPGA_OP_RUN_ATTENTION_VALUE`       |
| 10   | Attention Output Projection                            | PL                          | `op_attention_out_proj.*` / `FPGA_OP_RUN_ATTENTION_OUT_PROJ` |
| 11   | Attention Residual Add                                 | PL 或 PS                    | `op_add.*` / `FPGA_OP_RUN_ADD`                               |
| 12   | MLP 前 RMSNorm                                         | PL                          | `op_rmsnorm.*` / `FPGA_OP_RUN_RMSNORM`                       |
| 13   | SwiGLU MLP                                             | PL                          | `op_swiglu_mlp.*` / `FPGA_OP_RUN_SWIGLU_MLP`                 |
| 14   | MLP Residual Add                                       | PL 或 PS                    | `op_add.*` / `FPGA_OP_RUN_ADD`                               |
| 15   | Final RMSNorm                                          | PL                          | `op_rmsnorm.*` / `FPGA_OP_RUN_RMSNORM`                       |
| 16   | LM Head + Greedy Argmax                                | Orin 优先，PL 可选          | `op_lm_head.*` / `FPGA_OP_RUN_LM_HEAD`                       |

## 推荐集成顺序

```text
1. 单算子验证：RMSNorm、Linear、RoPE、GQA Repeat、Softmax、SiLU。
2. Attention 子图：RMSNorm -> QKV -> RoPE -> KV cache -> QK Softmax -> Value Sum -> Out Proj -> Add。
3. MLP 子图：RMSNorm -> SwiGLU MLP -> Add。
4. 单层 Transformer block：Attention 子图 + MLP 子图。
5. 24 层循环：PS 侧按 layer_id 依次调度，权重按层加载或常驻 DDR。
6. Decode one token：重点验证 KV cache 读写、position_offset 和输出 token。
7. Prefill：从短序列开始逐步增加 T，确认 DDR buffer 和 IP latency。
```

## 后续每个模块交付时要补哪些地方

每个 HLS IP 完成后，按下面顺序接入：

```text
1. 在 pl_ips/ 下新增该模块 manifest，写清顶层函数、端口、dtype、shape、寄存器和报告路径。
2. 在 Vivado Block Design 中导入 IP，给它分配 AXI-Lite base address。
3. 在 ps_runtime/src/ip_registry.c 中把对应 FPGA_xxx_BASEADDR 绑定到 Vivado 导出的 xparameters.h 宏。
4. 在 ps_runtime/src/op_xxx.c 中替换 UNSUPPORTED，占用 Vitis HLS driver 写寄存器、start、poll done。
5. 如果 Orin 要单独调用这个模块，在 orin_runtime/protocol.py 中补 payload 打包函数。
6. 在 integration_tests/ 中加入 Python golden `.npy` 对比脚本和误差阈值。
```

## 重要约束

`RMSNorm` 模块不应该绑定到 `layer0` 或 `prefill`。同一个 RMSNorm IP 只要输入是 `[row_count, 896]`，就可以被 attention 前 RMSNorm、MLP 前 RMSNorm、final RMSNorm、prefill 和 decode 复用。

`row_count` 不在框架里写死为 36。36 只是当前 golden prompt 的 prefill token 数。真实上限由 PS buffer 大小、DDR 空间、HLS IP 综合后的循环结构和时序共同决定。

KV cache 的估算值已经写入 `configs/memory_map.yaml`：每层每 token 约 512 bytes，24 层约 12 KiB/token。
