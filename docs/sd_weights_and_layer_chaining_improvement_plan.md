# SD 权重加载与层级融合执行改进方案

本文档分析当前 Qwen2.5 FPGA 运行链路、用户提出的“板端按层融合执行”路线，以及二者和“SD 卡保存全量权重”的关系。目标是形成一条有工程落地顺序的优化路线：先消除静态权重网络传输，再减少模块之间的 activation 往返，最后再评估是否需要真正的 PL 数据流流水执行。

目标工程：

- Vitis/PS 工程：`D:\FPGA_PRO\llmv1_proj\llme3_workspace\llm_app`
- Vivado/XSA 工程：`D:\FPGA_PRO\llmv1_proj\llme3_workspace\llm_wrapper`
- Orin runtime：`orin_runtime`
- 模型：`Qwen2.5-0.5B-Instruct`

## 1. 结论先行

当前工程不是层级融合执行，而是模块级 TCP RPC 运行：

```text
Orin 调 RUN_RMSNORM
Orin 调 RUN_QKV_PROJECTION
Orin 调 RUN_ROPE
Orin 调 RUN_KV_CACHE_UPDATE
Orin 调 RUN_QK_SOFTMAX
Orin 调 RUN_ATTENTION_OUT_PROJ
Orin 调 RUN_ADD
Orin 调 RUN_SWIGLU_MLP
Orin 调 RUN_LM_HEAD
```

虽然协议中已经预留：

```c
FPGA_OP_RUN_QWEN_LAYER = 100
FPGA_OP_RUN_PREFILL_BLOCK = 101
FPGA_OP_RUN_DECODE_ONE_TOKEN = 102
```

但当前 PS `fpga_runtime_dispatch()` 中没有 `case FPGA_OP_RUN_QWEN_LAYER`，所以它还不是 `RUN_LAYER` 方案。

用户提出的“网络只传每一层输入和每一层输出，板端完成层内多个算子”的方式是可行的，更专业地说是 **层级融合执行** 或 **layer-level fused execution**。推荐先做 **PS 调度型 RUN_LAYER**，再考虑真正 PL 内部 AXI-Stream 数据流流水。

三条路线的关系：

| 路线 | 解决的问题 | 改动范围 | 是否建议 |
|---|---|---|---|
| 当前模块级 TCP RPC | 单模块验证、调试、逐算子性能统计 | 已有 | 保留为 debug/reference |
| SD 卡全量权重 | 消除静态权重 TCP 传输 | PS/Vitis + Orin | 必做 |
| PS 调度型 RUN_LAYER | 消除层内中间 activation 反复走网络 | PS runtime + Orin runtime | 下一步主线 |
| PL 数据流流水执行 | 降低 PS 调度和 DDR 往返 | Vivado/HLS 架构大改 | 后续优化 |
| RUN_DECODE_ONE_TOKEN / full model board-side | 网络只传 token/控制和最终结果 | PS/PL/协议整体重构 | 长期目标 |

推荐主线：

```text
当前模块级 RPC
  -> 全量权重 SD 卡加载到 DDR
  -> 新增 PS 调度型 RUN_LAYER
  -> 评估 PL DDR 放 KV cache / workspace
  -> 再考虑 PL AXI-Stream 级算子流水
  -> 最终考虑 RUN_DECODE_ONE_TOKEN
```

## 2. 当前工程路线

当前工程运行模式是 Orin 主控、PS 被动执行单模块命令：

```text
Orin Python 负责模型图调度
  -> 每个 FPGA 模块单独打包 payload
  -> TCP request
  -> PS/lwIP 收包
  -> fpga_runtime_dispatch()
  -> dispatch_xxx()
  -> op_xxx_run()
  -> PL IP
  -> PS 组 response
  -> TCP 返回 Orin
```

当前 PS 支持的主要 opcode：

| opcode | 当前含义 |
|---|---|
| `RUN_RMSNORM` | 单次 RMSNorm |
| `RUN_EMBEDDING` | token embedding |
| `RUN_QKV_PROJECTION` | 单层 Q/K/V projection |
| `RUN_ROPE` | RoPE |
| `RUN_KV_CACHE_UPDATE` | KV cache 更新/GQA debug repeat |
| `RUN_QK_SOFTMAX` | attention score/softmax/value |
| `RUN_ATTENTION_OUT_PROJ` | attention output projection |
| `RUN_ADD` | residual add |
| `RUN_SWIGLU_MLP` | SwiGLU MLP |
| `RUN_LM_HEAD` | lm_head/argmax |

当前协议已预留但 PS 未实现的 opcode：

| opcode | 当前状态 |
|---|---|
| `RUN_QWEN_LAYER = 100` | Orin client 有 `run_layer()`，PS dispatch 未实现 |
| `RUN_PREFILL_BLOCK = 101` | 预留 |
| `RUN_DECODE_ONE_TOKEN = 102` | 预留 |

当前路线的优点：

- 单模块容易验证。
- 每个 IP 的输入输出清晰。
- 出错时能定位到具体模块。
- Orin 端保留 PyTorch reference，适合做数值对比。
- 对 Vivado 改动小，集成新 IP 比较直接。

当前路线的主要瓶颈：

- 静态权重可能反复经过 TCP 传输。
- 中间 activation 在 Orin 和 FPGA 之间来回传。
- 每层被拆成多次 TCP request/response。
- PS/lwIP 多次收包、拷贝、发包。
- 网络性能统计里混入很多模块间调度开销。

## 3. SD 卡全量权重在整体路线中的位置

SD 卡保存权重解决的是“静态权重不要再从 Orin 走网口传到板端”的问题。

它的运行方式不是“权重直接在 SD 卡上计算”，而是：

```text
离线阶段：
  Orin/PC 从 safetensors 导出 fp16/bf16 bin
  写入 SD 卡 0:/qwen25_weights/

板端启动阶段：
  PS mount SD
  PS 读取全部权重文件
  PS 写入 DDR 固定权重区
  PS flush cache
  PS 建立 weight registry

推理阶段：
  PL IP 从 DDR 权重区读取权重
  网络不再传静态权重
```

SD 权重方案应该覆盖所有静态模型权重：

| 模块 | SD/DDR 权重 |
|---|---|
| embedding | `model.embed_tokens.weight` |
| lm_head | 当前 tied 到 `model.embed_tokens.weight` |
| rmsnorm | 每层 input/post RMSNorm 和 final norm |
| qkv_projection | 每层 q/k/v weight 和 bias |
| attention_out_proj | 每层 o_proj.weight |
| swiglu_mlp | 每层 gate/up/down weight |

不属于 SD 权重的动态数据：

| 数据 | 原因 |
|---|---|
| 输入 token ids | 每次 prompt 不同 |
| hidden states / activation | 每层、每 token 动态变化 |
| q/k/v 当前输出 | 运行时中间结果 |
| KV cache | 运行过程中增长 |
| RoPE position/cos/sin | 和 position 相关，可计算或缓存 |
| logits/top token | 每次生成不同 |

SD 权重方案完成后，当前模块级 RPC 仍然会传 activation；它只是去掉 weight payload。要继续减少网络开销，就要进入 `RUN_LAYER`。

## 4. 当前板卡 DDR 资源判断

从当前 BSP/XSA 看，工程里有：

```text
PS DDR low  : 0x00000000  ~ 0x7FFFFFFF   2GB
PS DDR high : 0x800000000 ~ 0x87FFFFFFF  2GB
PL DDR4     : ddr4_0, C0.DDR4_MEM_SIZE = 2147483648, 2GB
```

也就是板上资源可以理解为：

```text
4GB PS DDR + 2GB PL DDR4
```

但工程实现上要区分“物理存在”和“当前软件/IP 能不能访问”：

| 内存 | PS A53 是否天然可写 | 当前多数算子是否能读 | 推荐用途 |
|---|---|---|---|
| PS DDR low | 是 | 是，通过 HP/HPC 到 PS DDR | 第一版权重区、普通 activation/workspace |
| PS DDR high | 是，但地址超过 32 bit | 取决于 IP 地址寄存器是否 64 bit | 后续扩展 |
| PL DDR4 | 不一定，需要 Vivado 地址桥接 | 当前主要给特定 PL 口，例如 KV cache | KV cache、大型 PL 内部 workspace |

因此第一版 SD 权重推荐加载到 PS DDR low 的高地址区域，而不是直接加载到 PL DDR：

```text
SD 卡
  -> PS f_read()
  -> PS DDR low 权重区，例如 0x40000000 起
  -> PL IP 通过 HP/HPC m_axi 读 PS DDR
```

如果要把权重放 PL DDR，必须确认：

- PS HPM 能通过 AXI interconnect 写 PL DDR MIG。
- 所有需要权重的 IP m_axi 能读 PL DDR MIG。
- 地址空间没有和 PS DDR 低地址重名造成歧义。
- PL DDR 初始化完成后 PS 才开始写。
- Cache 和 AXI 一致性路径清楚。

当前不建议第一版把静态权重放 PL DDR。PL DDR 更适合先放 KV cache 或后续板端层级执行的大块中间缓存。

## 5. 数据量估算

模型参数：

| 参数 | 值 |
|---|---:|
| hidden_size | 896 |
| vocab_size | 151936 |
| intermediate_size | 4864 |
| q_heads | 14 |
| kv_heads | 2 |
| head_dim | 64 |
| num_layers | 24 |
| max_seq | 2048 |
| 常用 rows | 36 |

全量静态权重：

| 数据 | 大小 |
|---|---:|
| shared embedding/lm_head | 272,269,312 bytes，约 259.66 MiB |
| 24 层 QKV/O/MLP/RMSNorm | 715,794,432 bytes，约 682.64 MiB |
| final norm | 1,792 bytes |
| 合计 | 988,065,536 bytes，约 942.29 MiB |

KV cache：

```text
K cache = 24 * 2048 * 2 * 64 * 2 = 12 MiB
V cache = 24 * 2048 * 2 * 64 * 2 = 12 MiB
K + V   = 24 MiB
```

当前 PS runtime 静态 buffer：

| buffer | 大小 |
|---|---:|
| activation_a | 16 MiB |
| activation_b | 16 MiB |
| workspace | 32 MiB |
| weights | 64 MiB |
| output | 16 MiB |
| 合计 | 144 MiB |

`RUN_LAYER` 中间 buffer 典型大小：

| 数据 | 公式 | 大小 |
|---|---|---:|
| hidden activation | `36 * 896 * 2` | 64,512 bytes |
| q | `36 * 14 * 64 * 2` | 64,512 bytes |
| k | `36 * 2 * 64 * 2` | 9,216 bytes |
| v | `36 * 2 * 64 * 2` | 9,216 bytes |
| attention score fp32 | `36 * 14 * 2048 * 4` | 约 3.94 MiB |
| score + prob 双份 | 约两倍 | 约 8 MiB |
| MLP gate/up/mul 单份 fp32 | `36 * 4864 * 4` | 约 0.67 MiB |

如果 `swiglu_mlp` IP 已经融合 gate/up/silu/mul/down，中间 MLP 大数组不需要暴露给 PS，PS 只需要管理输入 hidden 和输出 hidden。

结论：

```text
权重是最大项：约 942 MiB
KV cache 很小：约 24 MiB
RUN_LAYER 中间 buffer 通常几十 MiB 足够
PS DDR low 2GB 容量上能放下第一版方案
```

## 6. 推荐内存规划

第一版建议把权重放 PS DDR low，KV cache 可以继续用当前 PL DDR 设计或重新规划到干净地址。

推荐规划：

```text
PS DDR low 0x00000000 ~ 0x7FFFFFFF:

0x00000000 ~ 0x03FFFFFF   保留，避免把 KV cache 放 0 地址
0x04000000 ~ 0x0FFFFFFF   PS app / heap / stack / runtime 静态 buffer
0x10000000 ~ 0x13FFFFFF   RUN_LAYER workspace，64 MiB
0x14000000 ~ 0x15FFFFFF   PS DDR KV cache 备用区，32 MiB
0x40000000 ~ 0x7BCFFFFF   全量 SD 权重加载区，约 957 MiB
```

权重区内部：

```text
0x40000000                  shared embedding/lm_head
0x50400000                  layer00 权重
0x50400000 + N * 0x01D00000 layerN 权重
0x7BC00000                  final norm
```

PL DDR4 推荐用途：

```text
PL DDR4 2GB:
  优先用于 KV cache
  其次用于 attention 大中间缓存
  再考虑把某些只在 PL 内部使用的数据搬过去
```

当前代码里 KV cache base 是：

```c
KV_GQA_PL_DDR_K_BASEADDR = 0x00000000
KV_GQA_PL_DDR_V_BASEADDR = 0x00C00000
```

这在 PL DDR 视角可以成立，但在 PS DDR 视角容易和程序低地址混淆。后续建议在命名和注释里明确：

```text
KV_GQA_PL_DDR_* 是 PL DDR address，不是 PS DDR address
FPGA_WEIGHT_DDR_* 是 PS DDR address
```

否则后续维护很容易把两套 0x00000000 地址空间看成同一个。

## 7. 层级融合方式一：PS 调度型 RUN_LAYER

这是最推荐的下一步。它保留现有 Vivado 中的多个 IP，不要求第一时间改 HLS 接口或 AXI-Stream。PS 新增一个层级 dispatch，在板端顺序调用已有 `op_*_run()`。

目标网络形态：

```text
Orin
  -> RUN_QWEN_LAYER(layer_id, start_pos, rows, hidden_in)
PS 内部执行一整层
  -> 返回 hidden_out
```

层内部执行顺序：

```text
hidden_in
  -> input RMSNorm
  -> QKV Projection
  -> RoPE
  -> KV Cache Update
  -> QK Softmax / Attention Value
  -> Attention Out Projection
  -> Residual Add
  -> post-attention RMSNorm
  -> SwiGLU MLP
  -> Residual Add
  -> hidden_out
```

和当前模块级 RPC 的区别：

| 项目 | 当前模块级 RPC | PS 调度型 RUN_LAYER |
|---|---|---|
| Orin 调用次数 | 每层约 8 到 10 次 | 每层 1 次 |
| 中间结果 | 反复返回 Orin | 留在板端 workspace |
| 权重来源 | TCP 或 SD | SD/DDR registry |
| PS 工作 | 单 opcode 单 op | 一个 opcode 串多个 op |
| Vivado 改动 | 无 | 通常无 |
| 调试难度 | 低 | 中等 |

`RUN_LAYER` payload 建议只包含必要动态信息：

```c
typedef struct __attribute__((packed)) {
    uint32_t layer_id;
    uint32_t rows;
    uint32_t hidden_size;
    uint32_t start_pos;
    uint32_t flags;
    uint32_t input_bytes;
} fpga_run_layer_request_t;

/* payload 后接 hidden_in[input_bytes] */
```

response：

```c
typedef struct __attribute__((packed)) {
    uint32_t layer_id;
    uint32_t rows;
    uint32_t hidden_size;
    uint32_t output_bytes;
    uint32_t board_total_time_us;
    uint32_t hw_total_time_us;
} fpga_run_layer_response_t;

/* response 后接 hidden_out[output_bytes] */
```

正常 response header 不扩大；这些是 `RUN_LAYER` payload 内部自己的小 header。

PS 端新增：

```c
static fpga_status_t dispatch_qwen_layer(
    fpga_runtime_t *runtime,
    const fpga_request_header_t *request,
    const uint8_t *payload,
    uint8_t *response_payload,
    uint32_t response_payload_capacity,
    uint32_t *response_payload_bytes,
    uint32_t *hw_time_us);
```

`fpga_runtime_dispatch()` 增加：

```c
case FPGA_OP_RUN_QWEN_LAYER:
    return dispatch_qwen_layer(...);
```

关键点：`dispatch_qwen_layer()` 不要再调用现有 `dispatch_*()` 的 TCP payload 解析逻辑，而是直接调用 `op_*_run()`。原因是 `dispatch_*()` 面向网络 payload，会复制/拆包；`RUN_LAYER` 需要的是板端 buffer 之间传地址。

## 8. RUN_LAYER 中间 buffer 规划

`RUN_LAYER` 需要固定 workspace 子分配。建议用一个小的 layout 结构，不要到处手写 offset：

```c
typedef struct {
    fpga_buffer_t hidden_a;
    fpga_buffer_t hidden_b;
    fpga_buffer_t rms1;
    fpga_buffer_t q;
    fpga_buffer_t k;
    fpga_buffer_t v;
    fpga_buffer_t rope_q;
    fpga_buffer_t rope_k;
    fpga_buffer_t attn_ctx;
    fpga_buffer_t attn_proj;
    fpga_buffer_t rms2;
    fpga_buffer_t mlp_out;
} fpga_layer_workspace_t;
```

可以复用 buffer，减少占用：

```text
hidden_a       输入 hidden / residual base
hidden_b       临时 hidden / 最终输出
rms1           input norm 输出
q/k/v          qkv 输出
rope_q/rope_k  rope 输出，可覆盖 q/k
attn_ctx       attention value 输出
attn_proj      attention out projection 输出
rms2           post norm 输出
mlp_out        MLP 输出
```

更节省的 ping-pong 思路：

```text
hidden_a = layer input / residual0
hidden_b = norm/attention/add/mlp 的交替输出
q/k/v    = attention 阶段专用
scratch  = qk_softmax/attention 临时区
```

注意事项：

- 每个 buffer 起始地址 64 字节对齐。
- PL IP 写完后，PS 读或下一个 IP 读之前要处理 cache。
- 如果是 PL IP 直接读前一个 PL IP 写出的 DDR，PS 中间不读，也仍要确认 cache 不会覆盖。
- 不要让 workspace 和 SD 权重区重叠。
- 不要让 workspace 和 KV cache 重叠。

## 9. RUN_LAYER 与 SD 权重 registry 的关系

`RUN_LAYER` 必须建立在 SD 权重 registry 之上，否则每一层内部还是需要权重 payload，网络开销无法真正降低。

运行时取权重方式：

```text
input RMSNorm:
  registry_get(RMS_IN, layer_id)

QKV:
  registry_get(QKV_WQ, layer_id)
  registry_get(QKV_WK, layer_id)
  registry_get(QKV_WV, layer_id)
  registry_get(QKV_BQ, layer_id)
  registry_get(QKV_BK, layer_id)
  registry_get(QKV_BV, layer_id)

Attention Out:
  registry_get(ATTN_OUT, layer_id)

Post RMSNorm:
  registry_get(RMS_POST, layer_id)

SwiGLU:
  registry_get(MLP_GATE, layer_id)
  registry_get(MLP_UP, layer_id)
  registry_get(MLP_DOWN, layer_id)
```

所以 `RUN_LAYER` 不是替代 SD 权重，而是依赖 SD 权重。

两者分工：

| 功能 | SD 权重 | RUN_LAYER |
|---|---|---|
| 消除权重网络传输 | 是 | 依赖它 |
| 消除层内中间结果网络传输 | 否 | 是 |
| 减少 TCP 往返 | 否 | 是 |
| 降低启动后 load_seconds | 是 | 间接受益 |
| 降低 generate_seconds | 部分 | 明显 |

## 10. 层级融合方式二：PL 内部 AXI-Stream 数据流流水

PL 真流水是更激进的实现。它不是 PS 顺序启动多个 IP，而是在 Vivado/HLS 层把算子通过 AXI-Stream 或专用 buffer 串起来。

形态：

```text
RMSNorm IP
  -> stream
QKV IP
  -> stream/DDR
RoPE IP
  -> stream/DDR
Attention IP
  -> stream
Attention Out IP
  -> stream
Add IP
  -> stream
RMSNorm IP
  -> stream
SwiGLU IP
  -> stream
Add IP
```

优点：

- PS 控制次数进一步减少。
- 中间 DDR 写读可以减少。
- 有机会提升吞吐。
- 更接近真正 FPGA 加速器形态。

难点：

- HLS 接口要重构，不能只靠现有 TCP payload。
- 每个 IP 的吞吐、latency、backpressure 要匹配。
- attention/qk_softmax/KV cache 这类依赖 seq 的模块不一定适合纯 stream。
- debug 难度高，单模块观察点减少。
- Vivado 地址、时钟、复位、FIFO 深度都会变复杂。

因此建议在 PS 调度型 `RUN_LAYER` 跑通并稳定后，再考虑 PL 真流水。否则很容易同时面对协议、PS、Vivado、HLS 多处变量，定位问题会很痛。

## 11. 网络开销对比

以 `rows=36, hidden=896, bf16` 估算：

```text
hidden activation = 36 * 896 * 2 = 64,512 bytes
```

当前模块级 RPC，即使权重已经 SD 化，层内中间结果仍会多次走网络：

```text
hidden -> rmsnorm -> Orin
rms1 -> qkv -> Orin
q/k/v -> rope -> Orin
rope q/k/v -> attention -> Orin
context -> attention_out -> Orin
attn_out + residual -> add -> Orin
hidden -> rmsnorm -> Orin
rms2 -> swiglu -> Orin
mlp_out + residual -> add -> Orin
```

PS 调度型 `RUN_LAYER` 后：

```text
每层 request  : hidden_in 约 64 KB
每层 response : hidden_out 约 64 KB
每层合计      : 约 129 KB + 小 header
24 层         : 约 3 MB / prefill chunk
```

这只是层级输入输出，不包含 embedding/lm_head。相比当前按模块传中间 activation，网络往返和总字节都会显著下降。

如果未来做到 `RUN_DECODE_ONE_TOKEN`：

```text
Orin -> token id / position / control
board -> next token / optional logits
```

网络开销会更低，但那已经不是“每层输入输出”，而是完整 decode loop 下放到板端。

## 12. 推荐落地路线

### A. 保留当前模块级 RPC 作为 reference

当前模块级路线不要删除。它继续用于：

- 单模块 bring-up
- 数值对比
- 新 IP 接入
- 性能拆解
- `RUN_LAYER` 出错时定位是哪一个 op 出问题

### B. 完成全量 SD 权重

目标：

```text
所有静态权重都从 SD 卡加载到 DDR
所有模块正常运行时不再通过 TCP 上传权重
```

验收：

- 板端启动打印 `[SD] all weights ready`。
- Orin 使用 `--fpga-weight-source sd`。
- embedding/lm_head/qkv/attention_out/swiglu/rmsnorm 的 request bytes 不包含 weight bytes。
- 单模块 token 结果和 TCP 权重路径一致。

### C. 新增 PS 调度型 RUN_LAYER

目标：

```text
Orin 每层只发一次 RUN_QWEN_LAYER
层内中间 activation 不回 Orin
PS 在板端顺序调已有 op_*_run()
```

需要改：

- PS 新增 `dispatch_qwen_layer()`。
- PS 新增 `fpga_layer_workspace` 子分配。
- PS `fpga_runtime_dispatch()` 增加 `FPGA_OP_RUN_QWEN_LAYER`。
- Orin 新增 `--fpga-execution-mode module|layer`。
- Orin layer 模式下调用 `client.run_layer()`。
- `RUN_LAYER` 内部从 SD weight registry 取权重。

验收：

- 单层 layer0 输入输出与 Orin/PyTorch reference 对齐。
- 24 层 prefill 能跑通。
- `transport.total.request_frame_bytes` 显著下降。
- `transport.total.response_frame_bytes` 显著下降。
- 结果 token 与模块级路径一致或误差可解释。

### D. 优化 KV cache 和 workspace 放置

目标：

```text
PS DDR 放静态权重
PL DDR 优先放 KV cache 和 attention 大 scratch
```

需要确认：

- `qwen_kv_gqa_ddr_0` 的 `m_axi_gmem_k_cache/v_cache` 是否明确连接到 PL DDR4。
- PS 是否需要直接读写 PL DDR cache。如果不需要，PS 只传控制和当前 k/v 即可。
- 如果 PS 要读写 PL DDR，需要 Vivado 建 PS HPM 到 PL DDR MIG 的地址窗口。

验收：

- KV cache 不再和 PS 程序低地址混淆。
- 多 token decode 下 cache_len 正确。
- 不出现 PL IP timeout 或数据错层。

### E. 评估 PL 真流水

只有在 C/D 稳定后再做。先选一段最容易流水的子链：

```text
RMSNorm -> QKV
```

或者：

```text
Attention Out -> Add
```

不要一开始把整层所有模块都 AXI-Stream 串起来。attention/KV/softmax 这块状态多，适合后处理。

## 13. 关键风险和规避

| 风险 | 表现 | 规避 |
|---|---|---|
| PS DDR/PL DDR 地址混淆 | 写了一个 0 地址，以为是 PL DDR，实际碰到 PS 程序区 | 明确命名 `PS_DDR_*` 和 `PL_DDR_*` |
| IP 地址宽度不足 | 高地址权重读错或 timeout | 第一版权重放低 2GB 的 `0x40000000` 起 |
| SD 权重 dtype/layout 不一致 | token 不一致 | 导出保持 TCP 路径 layout，不转置 |
| cache 未 flush/invalidate | 结果随机错 | SD load 后 flush，IP 写 output 后 invalidate |
| RUN_LAYER 复用 dispatch_* | 多余拷贝、payload 格式不匹配 | 直接调用 `op_*_run()` |
| fallback 混入性能测试 | JSON 里 wire bytes 异常大 | `--fpga-weight-source sd` 强制失败即退出 |
| workspace 重叠 | 后一个 op 覆盖前一个 op 的 residual | 用统一 layout 和边界检查 |

## 14. 性能统计建议

当前模块级 RPC 保留：

```text
transport.by_opcode.<RUN_*>
request_frame_bytes
response_frame_bytes
board_total_time_ms
hw_time_ms
```

新增 `RUN_LAYER` 后建议统计：

```json
{
  "execution_mode": "layer",
  "transport": {
    "total": {
      "wall_time_ms": 0,
      "board_total_time_ms": 0,
      "hw_time_ms": 0,
      "request_frame_bytes": 0,
      "response_frame_bytes": 0,
      "effective_wire_mbps": 0
    },
    "by_opcode": {
      "RUN_QWEN_LAYER": {
        "calls": 24,
        "avg_board_total_time_us": 0,
        "avg_hw_time_us": 0,
        "request_frame_bytes": 0,
        "response_frame_bytes": 0
      }
    }
  },
  "layer_stats": [
    {
      "layer_id": 0,
      "board_total_time_us": 0,
      "hw_total_time_us": 0,
      "rms1_hw_us": 0,
      "qkv_hw_us": 0,
      "rope_hw_us": 0,
      "kv_hw_us": 0,
      "qk_softmax_hw_us": 0,
      "attn_out_hw_us": 0,
      "add1_hw_us": 0,
      "rms2_hw_us": 0,
      "swiglu_hw_us": 0,
      "add2_hw_us": 0
    }
  ]
}
```

如果担心 JSON 过长：

- 默认只记录 layer 平均值。
- debug 模式才记录每层每 op 明细。
- PS response 默认只返回 `RUN_LAYER` 总平均时间。
- Orin 侧用本地计时统计网络 wall time。

## 15. 最终推荐架构

短中期最合理架构：

```text
SD 卡：
  保存全部静态权重 bin

PS DDR：
  保存从 SD 加载出来的全部静态权重
  保存普通 activation/workspace

PL DDR：
  优先保存 KV cache
  可保存 attention scratch 或后续 PL 内部中间缓存

PS runtime：
  保留模块级 RUN_* debug 路径
  新增 RUN_QWEN_LAYER 性能路径
  从 weight registry 取每层权重

Orin runtime：
  module 模式用于调试
  layer 模式用于性能测试
  `--fpga-weight-source sd` 强制不上传静态权重
```

长期架构：

```text
Orin 只负责 tokenizer / sampling / 高层控制
PS/PL 负责一层、一个 block，甚至一个 token 的完整 decode
网络只传 token、position、采样配置和最终 token/logits
```

## 16. 下一步具体动作

建议下一步按这个顺序做：

1. 固化 DDR memory map，明确 PS DDR 权重区、RUN_LAYER workspace、PL DDR KV cache。
2. 完成 SD 全量权重导出和板端加载。
3. 修改各单模块 dispatch，使 SD 模式下不再接收 weight payload。
4. 新增 `dispatch_qwen_layer()`，先只跑 layer0，输出 hidden_out。
5. Orin 增加 `--fpga-execution-mode layer`。
6. 做 layer0 数值对齐，再扩展到 24 层。
7. 跑 1 到 8 token 性能测试，和当前 module 模式表格对比。
8. 如果 layer 模式的网络开销仍是瓶颈，再讨论 PL 真流水。

判断是否成功的核心指标：

```text
weight_upload_bytes = 0
RUN_QWEN_LAYER calls = num_layers * token/chunk 次数
模块级 RUN_* calls 明显减少
total_wire_bytes 明显下降
tokens_per_second 提升
generated token 与 reference 一致或误差可解释
```
