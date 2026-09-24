# AXU9EGB 上 Qwen2.5-0.5B 的 FPGA 内存实现计划

## 1. 目的与开发目标

本文档为本仓库中的 FPGA 模块提供存储和实现计划，依据 AXU9EGB 开发板的硬件资源、当前仓库代码和已有测试结果制定。

本项目按“先建立可复现基线，再验证专用内存，最后扩展完整子图”的顺序推进。当前阶段的目标不是把完整模型一次性放入 FPGA，而是建立可测量、可复现、不会混淆 PS DDR 与 PL DDR 的运行时内存体系。

### 1.1 当前可复现基线

```text
Orin 运行时
  -> TCP 请求
  -> Zynq PS 运行时
  -> AXI-Lite 控制寄存器
  -> PL HLS IP
  -> PS DDR（当前仓库可复核的主数据路径）
  -> BRAM/BDRAM（局部分块、FIFO、LUT 和累加器）
```

当前基线必须满足：

- PS 顺序调度 IP，先保证单次调用、地址、缓存刷新和结果校验正确。
- 大型激活、当前算子权重和 TCP 暂存使用 PS DDR；AXI-Lite 只保存地址、形状参数、标志和状态。
- `qwen_kv_gqa_ddr.m_axi_plddr` 只有在 Vivado 中确认 PL DDR4 MIG/控制器、地址段和导出的 XSA 后，才能称为 PL DDR 路径。
- BRAM/BDRAM 只用于局部 tile、FIFO、LUT、小常量和累加器，不作为全局模型缓存。

### 1.2 本阶段验收目标

1. 固化 PS DDR 运行时内存布局，至少为当前运行时预留 512MiB，建议按 640MiB 规划，并通过 linker/XSA 证明区域不重叠。
2. 将模型文件放在 eMMC、Micro SD 或 PCIe M.2 SSD 等非易失存储中；运行时再加载到 PS DDR 或已验证的 PL DDR。DDR 内容不能作为断电后的模型持久化介质。
3. 先完成 RMSNorm、KV/GQA Cache、Residual Add 以及必要的 timing 拆分；LM Head 只作为独立验证模块，当前完整生成默认回退 Orin。
4. 只有在 PL DDR MIG/XSA 地址验证通过后，才启用 PL DDR KV cache；随后再考虑权重常驻、RoPE/Softmax/Value 融合和完整 24 层运行。
5. 将 Multi Module 定位为连通性验证，不能把当前 QKV、Attention Out Projection、SwiGLU MLP 和 LM Head 的测试耗时当作生产吞吐目标。

完整 tied-BF16 模型约需要 942.24MiB 的权重空间；全部常驻不是当前阶段的前置条件。若后续选择全量常驻，应单独规划至少 1.25GiB 的模型区，并保留操作系统、应用和运行时余量。

## 2. 开发板内存条件

AXU9EGB / XCZU9EG 可用内存资源：

| 资源                    |                容量 | 推荐用途                                                                  |
| ----------------------- | ------------------: | ------------------------------------------------------------------------- |
| PS DDR4                 | 4 GB，64-bit，BANK504 | PS 运行时缓冲区、TCP 暂存、模型权重上传/缓存、软件可见的张量               |
| PL DDR4                 | 2 GB，32-bit，BANK64/65 | 仅在 PL DDR4 MIG/地址段/XSA 验证后作为运行期 KV cache 和 PL 工作区          |
| PL BRAM/BDRAM           | 约 32.1 Mb，约 4 MB | 本地分块 (tiles)、FIFO、LUT、行缓冲区、累加器                             |
| 寄存器 / AXI-Lite       |        较小控制空间 | IP 控制、地址、标量参数、状态                                             |
| eMMC / Micro SD         |         非 DDR 存储 | 模型文件、系统文件和运行时文件；启动后加载到 DDR                          |
| M.2 PCIe x1 SSD         |         非 DDR 存储 | 大模型文件和高速文件；需要 PS PCIe 软件支持，不是直接的 PL DDR 地址空间     |
| QSPI Flash              | 2 x 256Mbit         | 启动镜像、bitstream、ARM 应用和小型用户数据；容量不足以存放完整模型权重       |

重要的潜在影响：

```text
BRAM 非常稀缺。
一个激进的 HLS 模块可能会消耗掉大部分 BRAM。
SwiGLU MLP 目前报告占用约 777 个 BRAM_18K，因此设计必须避免在其他地方添加大型 BRAM 缓存。
```

## 3. 全局存储策略

### 3.1 DDR 是大型数据的默认选择

在以下情况使用 DDR：

- 隐藏状态 (Hidden states)：`[T, 896]`
- Q/K/V 张量
- 当 `T` 或 `cache_len` 较大时的注意力分数和概率
- 如果未保留在一个融合 IP 内部的 MLP 中间输出
- 模型权重
- LM Head 权重和 logits
- KV 缓存
- 调试输出

PS DDR 缓冲区应：

- 64 字节对齐
- 在 PL 读取之前刷新 PS 数据缓存 (cache flushed)
- 在 PS 读取之前使 PL 写入的数据缓存失效 (cache invalidated)
- 通过 64 位 AXI-Lite 地址寄存器传递给 IP

PL DDR 缓冲区不属于 A53 的普通数据缓存；其一致性由 PL DDR MIG/控制器、AXI 通路和 IP 完成状态保证。若以后增加 PS 访问 PL DDR 的桥接路径，必须单独定义该路径的 cache/coherency 规则。

### 3.2 寄存器仅用于控制

在以下情况使用 AXI-Lite 寄存器：

- `ap_start`、`ap_done`、`ap_idle`、`ap_ready`
- 输入/输出 DDR 地址
- `layer_id`
- `row_count` / `T`
- `start_pos`
- `token_count`
- `hidden_size`
- `head_dim`
- `flags`
- 标量常量，如 `eps`、`scale`、重复惩罚等
- 输出标量状态，如 `selected_token`、`selected_score`、`cache_len`

不要将张量有效载荷 (payloads) 放在寄存器中。

### 3.3 BRAM/BDRAM 用于局部性，而非容量

在以下情况使用 BRAM/BDRAM：

- 行或分块 (tile) 缓冲区
- 当前正在消耗的小权重分块
- 每行的累加器
- softmax max/sum 缓冲区
- SiLU LUT
- RoPE cos/sin 窗口
- AXI stream FIFO
- 针对窄或对 burst 访问不友好的数据模式的暂存缓冲区

在以下情况避免使用 BRAM：

- 完整的层权重
- 完整的 KV 缓存
- 完整的注意力分数矩阵
- LM Head 权重
- 嵌入表 (embedding table)
- 跨调用或跨会话的激活历史

### 3.4 PS DDR 和 PL DDR 的划分

推荐的划分方案：

```text
PS DDR:
  - TCP 接收/发送缓冲区
  - 运行时 activation_a / activation_b / workspace / output
  - 权重上传暂存
  - 可选的软件侧权重缓存

PL DDR:
  - KV 缓存 K/V 区域
  - 未来归 PL 管理的长生命周期工作区
  - 在运行时稳定并完成 MIG/XSA 地址验证后，可选的单层权重窗口
```

对于当前代码库，请保持首个稳定版本尽可能简单：

```text
PS DDR 处理大多数算子 (operator) 的输入/输出缓冲区。
PL DDR 仅在物理连接和地址段验证通过后专门用于 KV 缓存。
未完成验证前，不把 PL DDR 作为当前仓库的默认可用内存。
```

## 4. 推荐的运行时缓冲区布局

当前运行时使用：

| 缓冲区           | 当前大小 | 推荐角色                             |
| ---------------- | -------: | ------------------------------------ |
| `activation_a` |    16 MB | ping 隐藏/输入缓冲区                 |
| `activation_b` |    16 MB | pong 隐藏/残差缓冲区                 |
| `workspace`    |    32 MB | Q/K/V，注意力临时数据，历史/调试数据 |
| `weights`      |    64 MB | 单个算子或单层权重的暂存             |
| `output`       |    16 MB | 算子输出 / 响应暂存                  |

这有利于单算子的初步调试 (bring-up)。

为了实现完全稳定的执行，请使用以下策略：

```text
activation_a:
  当前隐藏状态或当前算子输入

activation_b:
  残差分支副本或下一个隐藏状态

workspace:
  Q/K/V 临时数据
  注意力分数/概率临时数据
  调试用途的重复输出
  LM Head 历史位图

weights:
  仅当前模块权重块
  而不是全部 24 层

output:
  当前模块输出或共享的顺序 scratch
  只有在将数据返回给 Orin 时才作为 TCP 响应暂存
  不允许并发模块同时写入
```

推荐的下一次升级：

```text
在 configs/memory_map.yaml 中添加显式命名的区域：
  activation_a
  activation_b
  workspace_attention
  workspace_mlp
  weight_stage
  lm_head_weight
  kv_cache_k_plddr
  kv_cache_v_plddr
  debug
```

## 5. 逐模块存储计划

### 5.1 模块 01: Token Embedding

当前建议：首先保留在 Orin 上。

如果要在 FPGA 上实现：

| 数据                                      | 存储                                    |
| ----------------------------------------- | --------------------------------------- |
| token ids                                 | PS DDR 或针对非常小解码批次的寄存器数组 |
| 嵌入表 (embedding table)`[151936, 896]` | 仅 DDR                                  |
| 输出隐藏状态`[T, 896]`                  | DDR 激活缓冲区                          |
| 较小控制参数                              | AXI-Lite 寄存器                         |

实现建议：

- 不要将嵌入表放入 BRAM 中。
- 解码模式可以直接从 DDR 读取一个 token 行。
- 预填充 (Prefill) 模式仅在 token ids 连续且有用时，才应 burst 读取连续行；否则预期是随机访问。
- 在核心 Transformer 块稳定之前，将此模块保持为可选。

### 5.2 模块 03 / 12 / 15: RMSNorm

将相同的通用 RMSNorm IP 用于注意力前置归一化、MLP 前置归一化以及最终归一化。

| 数据                         | 存储                      |
| ---------------------------- | ------------------------- |
| 输入`[T, 896]`             | DDR 激活 A/B              |
| 输出`[T, 896]`             | DDR 激活 A/B 或 output    |
| 归一化权重`[896]`          | BRAM 可行，DDR 可接受     |
| `eps`, `row_count`, 地址 | AXI-Lite 寄存器           |
| 局部求和 / 倒数平方根流水线  | 寄存器 / LUTRAM / 小 BRAM |

实现建议：

- RMS 权重在 BF16 中仅占 1792 字节，因此将其预加载到 BRAM 或保留在 DDR 中都是安全的。
- 为确保稳定，从 DDR 权重开始，因为当前接口已经支持它。
- 后续优化：如果时序和 BRAM 允许，将每层的两个 RMSNorm 权重或当前层权重缓存在 BRAM 中。
- 保持 `row_count` 在运行时可配置。不要硬编码 `T=36`。

### 5.3 模块 04: QKV Projection

| 数据                     | 存储                                |
| ------------------------ | ----------------------------------- |
| 输入隐藏状态`[T, 896]` | DDR 激活                            |
| Wq`[896, 896]`         | DDR 权重区域                        |
| Wk`[128, 896]`         | DDR 权重区域                        |
| Wv`[128, 896]`         | DDR 权重区域                        |
| bq/bk/bv                 | DDR 或小 BRAM                       |
| q`[T, 896]`            | DDR workspace/output                |
| k/v`[T, 128]`          | DDR workspace，然后作为 KV 模块输入 |
| 标量参数和地址           | AXI-Lite 寄存器                     |
| 累加器                   | 寄存器 / LUTRAM                     |

实现建议：

- 权重保存在 DDR 中。单层 QKV 权重在 BF16 中约为 2.06 MB，对 BRAM 来说太大了。
- 偏置较小且可以缓存在 BRAM 中，但出于初步调试目的，使用 DDR 更简单。
- Q 输出被 RoPE/QK 消耗；K/V 输出被 RoPE 和 KV 缓存更新消耗。
- 权重使用对 burst 友好的行主序 (row-major) 布局。
- 在仲裁验证完成之前，避免使 QKV 与另一个繁重的 DDR 读取器并发运行。

### 5.4 模块 05: RoPE

| 数据                                     | 存储                          |
| ---------------------------------------- | ----------------------------- |
| Q 输入/输出                              | DDR workspace                 |
| K 输入/输出                              | KV 缓存更新前的 DDR workspace |
| cos/sin 完整表                           | DDR 或初始化过的 ROM          |
| cos/sin 活跃位置窗口                     | BRAM/ROM/LUTRAM               |
| `position_offset`, `T`, `head_dim` | AXI-Lite 寄存器               |

实现建议：

- 解码模式仅需要一个位置，因此使用微小的寄存器/BRAM 窗口就足够了。
- 预填充模式应将活跃的 `[start_pos, start_pos + T)` cos/sin 范围加载到 BRAM 中（如果能改善时序）。
- 保持 Q 和 K 在 DDR 中，除非 RoPE 稍后与 QKV 融合。
- 如果 RoPE 被融合进 QKV，则避免将未旋转的 Q/K 写入 DDR。

### 5.5 模块 06 / 07: KV Cache Update 及其 GQA 重复

当前的实现使用了合并的 `qwen_kv_gqa_ddr` 路径。

| 数据                                                | 存储                      |
| --------------------------------------------------- | ------------------------- |
| 紧凑 K 输入`[T, 2, 64]`                           | PS DDR 暂存或小 BRAM 暂存 |
| 紧凑 V 输入`[T, 2, 64]`                           | PS DDR 暂存或小 BRAM 暂存 |
| 运行期 K 缓存                                       | 已验证的 PL DDR；否则不得默认启用 |
| 运行期 V 缓存                                       | 已验证的 PL DDR；否则不得默认启用 |
| 重复的 K/V 调试输出                                 | DDR workspace/output      |
| `layer_id`, `start_pos`, `token_count`, flags | AXI-Lite 寄存器           |
| 缓存长度/状态                                       | AXI-Lite 或 DDR 标量输出  |

目标 PL DDR 布局（必须由 Vivado/XSA 验证后才能启用）：

```text
K 缓存基址: 0x00000000, size 16MiB
V 缓存基址: 0x01000000, size 16MiB
```

容量估算：

```text
每层每个 token:
  K: 2 heads * 64 dim * 2 bytes = 256 字节
  V: 2 heads * 64 dim * 2 bytes = 256 字节
  总计 = 512 字节

所有 24 层:
  512 字节 * 24 = 12,288 字节/token

max_seq=2048:
  12,288 * 2048 = 25,165,824 字节，共 24 MiB
```

实现建议：

- 将 KV 缓存作为运行期状态保存在已验证的 PL DDR 中；DDR 断电后内容丢失，模型和会话状态仍需从非易失存储或 Orin 重新加载。
- 不要将重复的 GQA K/V 永久展开到 DDR 中。尽可能即时重复。
- 如果需要调试重复结果，仅为了测试才将重复的输出写入 workspace。
- 至少为 KV 缓存保留 32 MiB，以预留对齐和未来的元数据空间。
- 当前重复输出路径受 debug buffer 限制，`cache_len <= 64`；2048 token 是缓存容量规划，不代表当前完整 GQA 输出路径已经支持 2048 token。

### 5.6 模块 08: QK MatMul + Mask + Softmax

| 数据                           | 存储                                                   |
| ------------------------------ | ------------------------------------------------------ |
| Q`[T, 14, 64]`               | DDR workspace                                          |
| K 缓存`[24, seq, 2, 64]`     | PL DDR                                                 |
| 重复的/逻辑 K`[14, seq, 64]` | 即时生成或分块 BRAM                                    |
| 分数/概率                      | 用于解码/小分块的 BRAM；用于大型预填充的 DDR workspace |
| 掩码 (mask)                    | 从`start_pos/T/cache_len` 生成，尽可能不存储         |
| 缩放 (scale)                   | AXI-Lite 寄存器                                        |
| max/sum softmax 状态           | 寄存器 / BRAM                                          |

实现建议：

- 应首先优化解码路径：形状 `[14, 1, cache_len]`。
- 对于解码，将单头的一行分数保留在 BRAM 中，运行 max-sub-exp-sum-normalize，然后流式传输给 Attention Value。
- 对于预填充 `[14, T, T]`，如果 `T` 变大，分数/概率应该进入 DDR workspace 或者被分块。
- 避免在 DDR 中存储完整的注意力掩码。通过索引生成因果掩码。
- 使用数值稳定的 softmax：求最大值，减去最大值，exp/LUT 近似，求和，求倒数。

### 5.7 模块 09: Attention Value Sum

| 数据                          | 存储                            |
| ----------------------------- | ------------------------------- |
| 概率`[heads, T, cache_len]` | DDR workspace 或从 softmax 流入 |
| V 缓存                        | PL DDR                          |
| 上下文 (context)`[T, 896]`  | DDR 激活/workspace              |
| 单头累加器                    | 寄存器 / BRAM                   |

实现建议：

- 最佳的长期设计是融合 QK Softmax 和 Attention Value，从而不必将完整的概率写入 DDR。
- 为实现稳定的初步调试，将概率写入 DDR workspace 是可接受的。
- 解码模式可以流式传输概率行和 V 缓存行，以产生一个上下文向量。
- 保持重复的 V 处于逻辑层面；除非需要调试，否则不要永久实例化 `[14, cache_len, 64]`。

### 5.8 模块 10: Attention Output Projection

| 数据                       | 存储                    |
| -------------------------- | ----------------------- |
| 上下文/输入`[T, 896]`    | DDR 激活/workspace      |
| 输出投影权重`[896, 896]` | DDR 权重区域            |
| 输出`[T, 896]`           | DDR output 或激活缓冲区 |
| 累加器                     | 寄存器 / LUTRAM         |
| 地址和`T`                | AXI-Lite 寄存器         |

实现建议：

- 权重保留在 DDR 中。它在 BF16 中约为 1.53 MB。
- 该模块是繁重的 DDR 读取器，类似于 QKV。
- 为保证稳定性，请在 Attention Value 将上下文完全写入 DDR 后再运行。
- 仅在独立路径验证完毕后，后续优化才能将 Attention Value 与 Output Projection 融合。

### 5.9 模块 11 / 14: Residual Add

| 数据                 | 存储                 |
| -------------------- | -------------------- |
| 残差输入`[T, 896]` | DDR 激活 A/B         |
| 分支输出`[T, 896]` | DDR output/workspace |
| 累加输出`[T, 896]` | DDR 激活 A/B         |
| 本地流水线值         | 寄存器               |
| 地址和`T`          | AXI-Lite 寄存器      |

实现建议：

- 这是一个流式处理模块；不需要太多 BRAM。
- 为了一致性可以保留在 PL 上，但早期的调试在 PS 上回退计算也是可以接受的。
- 使用 ping-pong 激活缓冲区，以避免在加法完成之前覆盖残差。

### 5.10 模块 13: SwiGLU MLP

| 数据                                | 存储                |
| ----------------------------------- | ------------------- |
| 输入`[T, 896]`                    | DDR 激活            |
| gate 权重`[4864, 896]`            | DDR 权重区域        |
| up 权重`[4864, 896]`              | DDR 权重区域        |
| down 权重`[896, 4864]`            | DDR 权重区域        |
| 输出`[T, 896]`                    | DDR output          |
| `x_buf`, `mid_buf`, `out_buf` | BRAM                |
| SiLU LUT                            | ROM / BRAM / LUTRAM |
| 行权重                              | BRAM/寄存器分块     |
| 地址                                | AXI-Lite 寄存器     |

实现建议：

- 将所有三个大型 MLP 权重都保留在 DDR 中。每层在 FP16/类似 BF16 的 16 位存储下总共约 26 MB。
- 当前的 HLS 设计已经为权重使用了 512 位宽的 DDR 数据打包。
- 这里的限制资源是 BRAM，而不是 DSP。
- 当前的 `mid_buf[T][I]` 是主要的 BRAM 压力点。如果完整系统利用率变得不稳定，这是首选优化目标。
- 对于完整的 24 层执行，不要尝试缓存所有的 MLP 权重。每次仅加载/缓存一层，或者仅将当前层的 MLP 权重保留在 DDR 区域中。
- 当前固定的 `T=36` 设计对于验证黄金预填充 (golden prefill) 不错，但是生产环境需要支持运行时配置 `T`，或者分为单独的解码/预填充核心。

### 5.11 可选模块 13: 独立的 SiLU

当前建议：将 SiLU 保留在 SwiGLU MLP 内部。

如果是独立实现的：

| 数据              | 存储            |
| ----------------- | --------------- |
| 输入激活          | DDR             |
| 输出激活          | DDR             |
| SiLU LUT          | BRAM/ROM/LUTRAM |
| 标量范围/表格配置 | 寄存器          |

实现建议：

- 独立的 SiLU 会增加 DDR 流量，因为它会写入中间激活结果。
- 它对于验证很有用，但对最终性能不是理想选择。

### 5.12 模块 16: LM Head + 贪婪 Argmax

| 数据                          | 存储                                     |
| ----------------------------- | ---------------------------------------- |
| 最终隐藏状态`[896]`         | DDR 激活                                 |
| LM Head 权重`[151936, 896]` | 仅 DDR                                   |
| 历史位图`[4748] uint32`     | DDR workspace 或每次运行复制到小 BRAM 中 |
| 可选的原始 logits`[151936]` | DDR output                               |
| 选定的 token                  | AXI-Lite 输出寄存器                      |
| 选定的分数                    | AXI-Lite 输出寄存器                      |

容量：

```text
LM Head 权重:
  151936 * 896 * 2 bytes = 272,269,312 字节
  约 260 MB

原始 logits:
  151936 * 2 bytes = 303,872 字节
```

实现建议：

- LM Head 权重必须驻留在 DDR 中。它放不进 BRAM。
- 倾向于在 PL 内部执行贪婪 argmax，并且仅返回 `selected_token` 和 `selected_score`。
- 仅在调试或主机明确要求时，才写入完整的 logits。
- 如果 `tie_word_embeddings=true`，则 embedding 和 LM Head 在逻辑上共享相同的表，但硬件仍应将其视为常驻 DDR 的表。

### 5.13 模块 99: 融合层的可选项

长期目标：

```text
RMSNorm -> QKV -> RoPE -> KV update -> QK softmax -> Attention Value -> Out Proj -> Add
RMSNorm -> SwiGLU MLP -> Add
```

存储建议：

- 仅在各个模块在板子上都稳定后才进行融合。
- 融合应该减少 DDR 往返传输，而不是将 BRAM 压力增加到无法满足时序闭合 (timing closure) 的程度。
- 在减轻其 BRAM 压力之前，不要将 SwiGLU 与不相关的模块进行融合。
- 首个有用的融合目标：QK Softmax + Attention Value，因为它避免了将完整的概率矩阵写入 DDR。

## 6. 建议的内存映射方向

现有的 `configs/memory_map.yaml` 已经有了逻辑区域。未来的明确映射可遵循这个方向：

```yaml
ddr_regions:
  activation_a:
    size: 16MiB
    alignment: 64
    owner: ps_runtime
    purpose: 当前隐藏状态 / 算子输入

  activation_b:
    size: 16MiB
    alignment: 64
    owner: ps_runtime
    purpose: 残差 / ping-pong 输出

  workspace_attention:
    size: 32MiB
    alignment: 64
    owner: ps_runtime
    purpose: q/k/v，注意力分数，注意力概率

  workspace_mlp:
    size: 32MiB
    alignment: 64
    owner: ps_runtime
    purpose: MLP 临时和调试缓冲区

  weight_stage:
    size: 64MiB
    alignment: 64
    owner: ps_runtime
    purpose: 当前算子/层权重

  lm_head_weight:
    size: 272269312
    alignment: 64
    owner: ps_runtime
    purpose: LM Head / tied embedding 权重

# 目标区域：只有 PL DDR MIG/控制器已接入并由 XSA 导出地址段后才启用。
pl_ddr_regions:
  kv_cache_k:
    base: 0x00000000
    size: 16MiB
    alignment: 64
    owner: qwen_kv_gqa_ddr
    address_source: exported_xsa

  kv_cache_v:
    base: 0x01000000
    size: 16MiB
    alignment: 64
    owner: qwen_kv_gqa_ddr
    address_source: exported_xsa
```

注意：

- 对于 2048 个 token 和 24 层，K/V 缓存目前总共需要 24 MiB。
- 使用 16MiB K + 16MiB V 可以得到一个整洁的 32MiB 预留。
- 当前代码和早期 bring-up 仍使用紧凑布局：K 为 12MiB，V base 为 `0x00C00000`。本节的 `0x01000000` 是留出 16MiB 窗口后的目标布局，不是当前代码已经采用的地址。
- 紧凑布局和留余量布局必须二选一，并同步 `fpga_platform_config.h`、KV manifest、Vivado Address Editor、XSA 和回归测试；不能只修改 MD。
- 保持基地址对齐且不重叠。
- 开发板手册只提供 PL DDR 的容量和物理 BANK，不提供上述 AXI 偏移；最终地址以 Vivado Address Editor、`get_bd_addr_segs` 和导出的 XSA 为准。
- 如果以后 PL DDR 也用于运行期权重窗口，则将权重置于 KV 缓存预留区域之后，并重新验证 MIG 带宽和仲裁。

## 7. 推荐的执行流程

### 7.1 解码单个 Token

推荐的稳定数据路径：

```text
activation_a 中的隐藏状态
  -> RMSNorm
activation_b 中的 norm_out
  -> QKV Projection
workspace 中的 Q
workspace 中的 K/V 紧凑表示
  -> RoPE
workspace 中旋转后的 Q
workspace 中旋转后的 K
  -> KV Cache Update
已验证的 PL DDR 中运行期 K/V（断电后需要重新建立）
  -> QK Softmax
BRAM 或 workspace 中的概率行
  -> Attention Value
workspace 中的上下文 (context)
  -> Attention Out Projection
output/workspace 中的 attn_out
  -> 与原始隐藏状态进行 Residual Add (残差加)
activation_a 或 activation_b 中注意力处理后的隐藏状态
  -> RMSNorm
activation_b 中的 mlp_norm
  -> SwiGLU MLP
output 中的 mlp_out
  -> Residual Add
activation_a 中的本层输出
```

### 7.2 预填充 (Prefill)

推荐的稳定数据路径：

```text
分块处理 prompt。
因为目前的黄金验证 (golden) 和 SwiGLU 路径使用的是块大小 36，所以从块大小 36 开始。
只有在验证了 DDR 缓冲区容量和时序之后才增加块大小。
```

对于预填充，注意力分数/概率存储可能会快速增长。在增加 `T` 之前使用平铺 (tiling)。

## 8. 稳定性规则

1. 每次启动只有一个处于活跃状态的计算 IP。
2. 保持所有的 IP 时钟/复位连接一致。
3. 不要在一个 DDR 输出区域中共享两个并发写入的计算结果。
4. 在 PL 读取之前刷新每个 PS 写入的 DDR 缓冲区。
5. 在 PS 读取之前使每个 PL 写入的 DDR 缓冲区无效。
6. 保持所有张量基地址 64 字节对齐。
7. 保持每个清单 (manifest) 中有记录且固定的寄存器映射。
8. 在添加更多本地缓冲区之前，将 BRAM 使用率保持在舒适的上限之下。
9. 将 SwiGLU 视为 BRAM 预算的把关者。
10. 首选 DDR 调试输出，而不是永久的 BRAM 调试存储。

## 9. 推荐实现优先级

### 阶段 A: 稳定当前的验证板卡路径

优先级：

```text
RMSNorm
KV Cache / GQA 联合路径
Residual Add
LM Head（可选独立验证）
```

操作：

- 先验证 PS DDR 运行时缓冲区、IP 地址、缓存刷新/失效和结果校验。
- 只有 PL DDR MIG/地址段/XSA 已验证时，才将 KV 缓存放入 PL DDR；否则只验证 IP 契约，不把它作为默认完整推理路径。
- LM Head 只验证分块加载和结果正确性；在当前约 11 秒/次的性能状态下，完整生成默认由 Orin 执行 LM Head。
- 对 PS DDR 验证每次调用前后的缓存刷新/失效；PL DDR 则验证 MIG/AXI 通路、IP 完成状态和 cache_len。
- 在完整预填充前验证单个 token 解码流程。

### 阶段 B: 添加线性注意力模块

优先级：

```text
QKV Projection
Attention Out Projection
Residual Add
```

操作：

- 使用现有的 m_axi DDR 接口。
- 使用 PS 运行时 ping-pong 激活策略。
- 在 `weight_stage` 中保持单层权重。
- 避免并发繁重的 DDR 读取。

### 阶段 C: 添加 RoPE, Softmax, Attention Value

优先级：

```text
RoPE
QK Softmax
Attention Value
```

操作：

- 仅针对活跃的 cos/sin 窗口和 softmax 行/分块状态使用 BRAM。
- 将完整的缓存和大型分数/概率张量保存在 DDR 中。
- 在独立验证后考虑融合 QK Softmax 和 Attention Value。

### 阶段 D: 小心集成 SwiGLU MLP

优先级：

```text
SwiGLU MLP
MLP residual add
```

操作：

- 将 MLP 权重保留在 DDR 中。
- 首先关注 BRAM 利用率。
- 如果完整系统无法完成布局/布线 (place/route)，优化或对 `mid_buf` 进行平铺。
- 在 SwiGLU 走线稳定之前，不要增加其他模块的 BRAM 使用率。

### 阶段 E: 完整单层及 24 层运行

操作：

- PS 管理层的循环。
- DDR 管理所有大型权重和激活。
- PL DDR 管理 KV 缓存。
- 除非添加了更大型的 DDR 权重管理器，否则每次仅加载/缓存当前层的权重。
- 除非调试，否则仅将最终 token 或选定的标量结果返回给 Orin。

## 10. 具体的注意事项列表 (Do/Do Not)

**要做 (Do):**

- 大型张量使用 DDR。
- KV 缓存使用 PL DDR。
- AXI-Lite 仅用于控制。
- 针对局部块 (tiles)、LUT 和累加器使用 BRAM。
- 使用 ping-pong 激活缓冲区。
- 为首个稳定的集成版本，将模块输出保持在 DDR 中。
- 仅在模块独立验证后才添加融合。

**不要做 (Do not):**

- 不要将完整的权重放入 BRAM 中。
- 不要将 LM Head 权重放入 BRAM 中。
- 不要将完整的 KV 缓存放入 BRAM 中。
- 除非调试，否则不要永久地在内存中将 GQA K/V 重复展开。
- 不要针对大的 `T` 将完整的注意力概率矩阵保留在 BRAM 中。
- 在仲裁得到验证前，不要并发运行多个繁重的 DDR IP。
- 除非该模块显式为一个固定的 golden-test 内核，否则不要在生产接口中硬编码 `T=36`。

## 11. 当前性能测试观察与优化方向

本节基于当前单模块和 Multi Module 端到端测试结果，记录已经暴露出的主要性能问题。当前测试的价值是定位瓶颈，而不是证明 FPGA 路径已经具备生产性能。

### 11.1 总体判断

当前系统的主要瓶颈不是 `load_seconds`。本次测试中 `load_seconds` 基本稳定在 0.48-0.55 秒；真正拖慢生成的是 `generate_seconds` / `wall_time_ms` 中混入的大 payload 上传、response 下行/序列化、PS 调度和部分 IP 等待。

按本次 TSV 测试字段观察：

| 现象 | 数据证据 | 判断 |
| --- | --- | --- |
| 大请求上传主导耗时 | `request_frame_bytes` 从约 629 MB 增长到约 5.02 GB 时，`wall_time_ms` 从约 22.7 s 增长到约 151.9 s；`response_frame_bytes` 仅约 3-4 MB | 最大绝对耗时瓶颈是运行期大 payload 上传/拷贝，必须优先消除每次 RUN 携带大权重或大中间张量 |
| response 下行/序列化受限 | 一组测试中 `avg_board_total_time_us` 约 5.6 ms/call，但 `response_frame_bytes` 从约 3.1 MB 增长到约 27.2 MB，`wall_time_ms` 从约 4.7 s 增长到约 42.1 s，`effective_wire_mbps` 稳定约 5.3 Mbps | 板端计算不是瓶颈，返回大 debug/output tensor 会被下行链路和序列化吞掉 |
| 板端执行与调度混合瓶颈 | QKV/Attention Out 类测试中 `avg_board_total_time_us` 可达 0.6-3.0 s/call，同时 request payload 也较大 | 需要拆分纯 IP wait、PS copy/cache、TCP 传输和首次权重加载，避免把全部 wall time 误判为 HLS 计算 |
| 疑似同步/队列异常 | 一组小 payload 测试总 wire 仅约 0.6-2.4 MB，但 `wall_time_ms` 达约 23-92 s，`effective_wire_mbps` 固定约 0.211 Mbps | 优先检查驱动同步点、串行队列、阻塞 wait 和 response flush，而不是先改 HLS 算子 |
| 高频轻量调用仍会放大开销 | RoPE/Residual 类单次板端时间不高，但 `request_count` 可到数百甚至 1000+ | 轻量算子应融合或批处理，避免独立 TCP 往返 |

按已有模块归因继续保留以下观察：

| 模块 | 主要现象 | 判断 |
| --- | --- | --- |
| RMSNorm | 缺少 `calls` 和 `board_time_ms` 记录 | 先补测量，暂不能判断板端真实成本 |
| KV/GQA Cache | 约 5.6 ms/call，8 token 累计约 1.1 s | 可接受，适合作为 PL DDR KV cache 路径继续保留 |
| QKV Projection | 1 token 时约 71 s 板端累计，约 2.96 s/call | 严重瓶颈，不适合按当前方式进入完整推理 |
| RoPE | 约 13 ms/call，但调用数高，8 token 已超过 1000 次调用 | 单次不算最大，但控制/调用次数过高，应融合或批处理 |
| QK Softmax | 约 17-52 ms/call，8 token 累计约 3.3 s | 中等瓶颈，应优先与 Attention Value 融合 |
| Attention Out Projection | 8 token 累计约 76.9 s，平均仍约 400 ms/call | 严重瓶颈，和 QKV 同类，需权重常驻和矩阵向量优化 |
| Residual Add | 8 token 累计约 23.8 ms，约 62 us/call | 板端很快，但单独 offload 会被 TCP/调度开销淹没 |
| LM Head | 稳定约 11.07 s/call | 当前最大单点瓶颈，第一版应优先回退 Orin |
| SwiGLU MLP | 稳定约 281 ms/call，8 token 累计约 53.9 s | HLS 计算稳定但仍很重，需要权重常驻和 BRAM/DDR 访问优化 |
| Multi Module | 1 token 约 212 s，2 token 约 254 s | 当前不具备可用吞吐，必须先移除或优化重瓶颈模块 |

注意：QKV Projection、Attention Out Projection、SwiGLU MLP 和 LM Head 的累计时间可能混入首次权重上传、重复 RUN payload、PS DDR 拷贝、cache flush/invalidate、response 输出整理和纯 IP wait。后续必须把首次加载成本、decode 增量成本和数据传输成本拆开统计。

### 11.2 当前实现暴露的问题

1. **运行期 request payload 过大是当前最需要先处理的问题。** 本次测试已经出现 5 GB 级 `request_frame_bytes`，对应 150 s 级 wall time。QKV、Attention Out Projection、SwiGLU MLP 和 LM Head 都是权重主导型算子，不能在每次 RUN 中携带大权重或重复上传大中间张量。

2. **大 response/debug 输出会把轻量 IP 的收益抵消。** 已有测试中板端单次只有毫秒级，但 response 增长到几十 MB 后 wall time 线性上升。除非调试，不应返回完整 logits、完整 GQA 展开结果、完整注意力概率或大块中间张量。

3. **LM Head 当前不适合放在 FPGA 路径中做端到端生成。** LM Head 权重约 260 MiB，每个 token 都要完成 `[151936, 896]` 的全词表打分和 argmax。当前约 11 秒一次调用，且容易触发 260 MiB 级权重上传或 logits 输出，第一版应默认回退 Orin。

4. **QKV 和 Attention Out Projection 的线性层实现吞吐过低。** 单层 QKV 权重约 2 MiB，Attention Out 权重约 1.53 MiB。当前秒级到百毫秒级的单次板端时间，说明它们仍处于 bring-up 形态，不能作为完整 24 层循环的默认加速路径。

5. **RoPE 和 Residual Add 的主要问题是调用次数和独立往返。** 单次板端时间不高，但数百到 1000+ 次调用会让控制、TCP 和 cache 开销吞掉收益。它们应该作为融合子图的一部分，而不是独立 TCP 往返算子。

6. **Multi Module 当前只是集成连通性验证，不是性能路径。** 1 token 只有约 0.0047 tokens/s，2 token 约 0.0079 tokens/s。当前不能继续把更多模块堆进默认路径，而应先切断大 payload、减少大 response 并拆分 timing。

### 11.3 优先改进顺序

#### P0: 先补齐端到端测量拆分

- 为 RMSNorm 补 `calls`、`board_time_ms`、`board_time_per_call_us`。
- 将 `wall_time_ms` / `generate_seconds` 拆成至少七段：TCP receive、请求解析、payload copy、cache flush/invalidate、IP wait、response pack、TCP send。
- 每个模块记录 `request_frame_bytes`、`response_frame_bytes`、`weight_upload_bytes`、激活 bytes、debug/output bytes 和是否复用已加载权重。
- 对 QKV、Attention Out、SwiGLU、LM Head 单独记录纯 `op_*_run()` 等待时间，避免把 TCP 和拷贝成本误判为 IP 计算成本。

#### P1: 先切断每次 RUN 的大 payload

- 模型权重文件放在 SD/eMMC/M.2 或由 Orin 上传一次。
- PS DDR 中维护明确的权重区域和 manifest，记录每层每个权重块的 base、size、dtype、layout。
- QKV、Attention Out、SwiGLU MLP 改为 `LOAD_WEIGHT_ONCE` + `RUN_WITH_WEIGHT_ADDR` 模式。
- LM Head 使用独立 260 MiB 级常驻权重区；除非调试，不写完整 logits，只返回 selected token/score。
- `weight_stage=64MiB` 继续用于当前层或当前算子的临时权重窗口，不要反复随每次 RUN payload 上传大权重。

#### P2: 限制 response 和 debug 输出

- 默认 response 只返回 selected token、selected score、状态码、计数器和必要的校验摘要。
- 完整 logits、完整 GQA 展开结果、完整注意力概率和大块中间张量只允许在显式 debug 模式返回。
- 对 debug 输出设置最大字节数和分页读取机制，避免一次 response 达到数十 MB。

#### P3: 调整默认 offload 策略

在权重常驻、response 限流和线性层吞吐优化完成前，默认不要启用以下模块进入完整生成：

```text
LM Head
QKV Projection
Attention Out Projection
```

建议默认保留或优先验证：

```text
KV/GQA Cache
Residual Add
QK Softmax 小规模解码路径
RMSNorm，但必须先补齐 board timing
```

SwiGLU MLP 可以保留为单模块性能优化对象，但不建议在当前状态直接放进 Multi Module 默认路径。

#### P4: 降低调用次数并做子图融合

优先融合：

```text
RoPE + KV Cache Update
QK Softmax + Attention Value
Residual Add + 前一模块输出写回
```

融合目标是减少 TCP/PS 调度次数和 DDR 往返，而不是增加 BRAM 到无法完成时序的程度。

#### P5: 优化重型 HLS IP

- QKV、Attention Out、SwiGLU、LM Head 必须使用连续 DDR burst 和足够宽的 m_axi 数据通路。
- 隐藏向量 `[896]` 应缓存到 BRAM/LUTRAM 小窗口中，避免对每个输出通道重复从 DDR 读取。
- 权重按硬件访问方向重排，避免 stride 访问。
- 对 decode 单 token 路径优先做矩阵向量优化，不要套用大 batch GEMM 思路。
- 在精度允许时评估 INT8/INT4 权重量化，降低 DDR 带宽压力。
- 对 LM Head 考虑 vocab 分片并行 argmax，避免单一路径顺序扫完整 151936 词表。

### 11.4 当前阶段推荐结论

当前阶段应将 Multi Module 定位为“连通性验证模式”，不要作为性能基准方案。下一步的目标不是继续堆更多模块，而是先解决：

```text
1. 端到端 timing 拆分
2. 切断每次 RUN 的大 payload
3. 限制 response/debug 大输出
4. 权重常驻
5. 线性层吞吐
6. LM Head 回退或重构
7. RoPE/Softmax/Value 的融合
```

在这些问题解决前，推荐的默认运行策略是：Orin 保留大线性层和 LM Head，FPGA 优先承担 KV cache、轻量 residual、可控规模 softmax，以及已补齐 timing 后确认收益的 RMSNorm。完整生成路径不得依赖每次 RUN 上传大权重或返回大块中间 tensor。

## 12. 总结

适合该开发板和本仓库的最稳定架构如下：

```text
控制平面 (Control plane):
  PS A53 + AXI-Lite 寄存器

大数据平面 (Large data plane):
  当前通过 m_axi 访问 PS DDR；PL DDR 仅在 MIG/XSA 地址验证后启用

运行期解码状态:
  PL DDR 验证通过后的 KV 缓存，断电后需要重新建立；验证前不作为默认路径

非易失模型存储:
  eMMC / Micro SD / PCIe M.2 SSD

本地加速内存:
  BRAM/BDRAM 仅用于 tiles, FIFOs, LUTs, 行缓冲区和累加器

集成策略:
  首先由 PS 进行顺序调度，随后有选择地进行融合
```

这将设计保持在真实的 AXU9EGB 硬件限制之内，同时为每个 FPGA 模块提供了清晰稳定的内存归属模型。
