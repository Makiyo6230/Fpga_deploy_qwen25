# AXU9EGB 上 Qwen2.5-0.5B PS/PL 实际代码分析与性能优化方案

> 文档状态：代码审查基线与优化实施方案  
> 更新时间：2026-09-21  
> 适用工程：`Fpga_deploy_qwen25`  
> 目标平台：AXU9EGB / Zynq UltraScale+  
> 目标模型：Qwen2.5-0.5B，hidden size=896，24 层，词表 151936  
> 当前范围：单请求、batch=1、greedy、自回归生成

## 1. 结论摘要

当前工程已经具备完整的 PS 中心化推理链路，但性能仍然受到以下因素限制：

1. PS 逐层、逐算子阻塞调用 PL IP，算子之间没有重叠执行；
2. QKV 和 Attention Out 使用 16 bit 标量数据类型，当前导出 M_AXI 为 32 bit，权重布局不利于 burst；
3. QKV 将 Q、K、V 分别计算，输入激活会重复读取；
4. Prefill 的 RoPE 按 token 启动 IP，而不是按 token block 启动；
5. PS 仍然执行 K/V shadow、Q/K/V 转置和 KV staging copy；
6. 每次算子调用都执行较大范围的 Cache flush/invalidate，并保留大量调试打印；
7. LM Head 对 151936 个词表项串行做 896 维点积，是 Decode 阶段的独立大瓶颈；
8. 多个 AXI master 最终汇聚到一个 SmartConnect 和一个 PS HP3 DDR 端口。

因此，当前优化重点不应首先放在 FP8，而应先解决 **数据布局、AXI 打包、PS 重复搬运和 LM Head 串行计算**。

根据现有测试记录，生成 8 个 token 约 524.3 s，其中 Decode 阶段约 42.6 s/token。这个结果与当前代码结构相符，但不代表 AXU9EGB 或 FPGA 算力的理论上限。

本次文档只描述方案，不修改 PS、HLS 或 Vivado 源码。

## 2. 代码基线和实际执行路径

### 2.1 当前路径：PS `RUN_GENERATE` 单请求调度

当前正式运行路径由 `fpga_scheduler_submit_generate()` 接收一次生成请求，再由 PS 内部状态机执行完整生成流程。上层调用方只负责提交 prompt token、生成长度和停止条件，后续层循环、KV Cache 管理和 token 选择全部在 PS 内完成。

核心代码：

- [fpga_inference_scheduler.c](../llm_sd_workspace/llm_app/src/fpga_inference_scheduler.c)
- [fpga_runtime.c](../llm_sd_workspace/llm_app/src/fpga_runtime.c)
- [fpga_tcp_server.c](../llm_sd_workspace/llm_app/src/fpga_tcp_server.c)

`fpga_scheduler_step()` 内部仍然是同步阻塞调用。因此，当前调度的请求处理虽然是单请求状态机，但 PL 算子之间仍未并行执行。

### 2.2 Prefill 和 Decode 状态机

```text
上层客户端
  └── RUN_GENERATE(prompt token IDs, max_new_tokens)
        └── PS scheduler
              ├── PREFILL_EMBED
              ├── PREFILL_LAYER × 24，row_count=prompt_len
              ├── FINAL_HEAD，产生第一个 token
              ├── DECODE_EMBED
              ├── DECODE_LAYER × 24，row_count=1
              ├── FINAL_HEAD
              └── 重复 DECODE_EMBED → DECODE_LAYER → FINAL_HEAD
```

对应代码位于 [fpga_inference_scheduler.c](../llm_sd_workspace/llm_app/src/fpga_inference_scheduler.c)。

对于 prompt 长度 36、生成 8 个 token 的测试：

- Prefill：24 次完整层调用，`row_count=36`；
- Decode Layer：通常为 7×24 次，`row_count=1`；
- Final Head：8 次；
- 每一次完整层内部仍然串行启动多个独立 IP。

### 2.3 单层实际执行顺序

完整层入口为 [dispatch_qwen_layer_full()](../llm_sd_workspace/llm_app/src/fpga_runtime.c)，实际顺序如下：

```text
hidden
  → input RMSNorm
  → QKV Projection
  → RoPE
  → K/V shadow（当前条件满足时执行）
  → PS K/V transpose
  → KV Cache Update，写 PL DDR
  → PS Q transpose
  → QK Softmax Attention，直接或间接读取 KV
  → Attention Output Projection
  → Attention Residual Add
  → post Attention RMSNorm
  → BF16 → FP16
  → SwiGLU MLP
  → FP32 → BF16
  → MLP Residual Add
  → hidden ping-pong
```

主要代码位置：

- 完整层：`llm_sd_workspace/llm_app/src/fpga_runtime.c`
- 算子 wrapper：`llm_sd_workspace/llm_app/src/op_*.c`
- 权重定位：`llm_sd_workspace/llm_app/src/sd_weight_store.c`
- PS buffer：`llm_sd_workspace/llm_app/src/fpga_buffers.c`

## 3. 当前测试数据与瓶颈对应关系

以下数据来自此前的板端测试记录，适合作为当前优化基线：

| 模块 | 总耗时 | 占比 | 代码层面的主要原因 |
|---|---:|---:|---|
| QKV | 112.4 s | 21.45% | 16 bit 标量数据访问、`OUT_PAR=4`、Q/K/V 三次计算，当前导出 M_AXI 为 32 bit |
| SwiGLU | 101.5 s | 19.35% | kernel 本身已有 512 bit 设计，但仍有大权重 flush 和 PS 格式转换 |
| Attention Out | 92.7 s | 17.68% | 权重按输出行布局，输入 x 重复读，当前导出 M_AXI 为 32 bit |
| LM Head | 88.0 s | 16.79% | 151936 个 vocab 项串行点积 |
| RoPE | 69.2 s | 13.21% | Prefill 按 token 启动 IP，并逐 token 拷贝 cos/sin |

### 3.1 时间统计的解释边界

`runtime_hw_timer_start()` 在完整层开始前调用，`runtime_hw_timer_stop()` 在完整层结束后调用。因此 `hw_time_us` 实际可能包含：

- PS 侧 `memcpy`；
- PS 侧 Q/K/V 转置；
- Cache flush/invalidate；
- AXI-Lite 寄存器配置；
- PL IP busy-poll 等待；
- 算子 wrapper 中的调试打印。

它不是纯粹的 PL 计算时间。后续性能报告必须至少拆成：

```text
PS preparation time
  = memcpy + transpose + cache maintenance + register programming

PL execution time
  = AP_START 到 AP_DONE

DDR transfer time
  = AXI read/write bytes、burst 长度、stall 和有效带宽
```

## 4. 重点问题与代码证据

### 4.1 QKV：计算并行度低、权重访问不连续

当前 HLS 实现在 [module/04_qkv_projection/hls/qkv_kernel.cpp](../module/04_qkv_projection/hls/qkv_kernel.cpp) 中使用：

```cpp
W[(o + 0) * H + h]
W[(o + 1) * H + h]
W[(o + 2) * H + h]
W[(o + 3) * H + h]
```

当前布局是 `W[OUT][H]`。固定 `h` 时，4 个权重位于不同的输出行，不是连续地址，难以形成高效 burst。

同时，`qkv_proj()` 连续调用三次 `linear_layer()`，输入 x 会分别为 Q、K、V 读取。

QKV 头文件还通过 `static_assert` 将 `OUT_PAR` 固定为 4，见 [qkv_kernel.hpp](../module/04_qkv_projection/hls/qkv_kernel.hpp)。这意味着不能只修改一个宏就得到 16 路或 32 路并行。

对应 HLS 报告：

- [qkv_proj_csynth_axu9eg.rpt](../module/04_qkv_projection/reports/qkv_proj_csynth_axu9eg.rpt)
- 最大估算延迟约 1.556 s；
- 资源约 7 DSP、8 BRAM，显示计算资源没有被充分使用。

### 4.2 Attention Out：与 QKV 存在同构问题

Attention Out 在 [attention_output_kernel.cpp](../module/10_attention_out_proj/hls/attention_output_kernel.cpp) 中同样使用：

```cpp
weight[(out + lane) * H + in]
```

这会导致：

- 固定 `in` 时权重地址跨行；
- x 在每个输出 tile 中重复读取；
- `OUT_PAR` 固定为 4；
- 当前导出 IP 的 M_AXI 数据宽度为 32 bit，无法直接匹配目标宽 burst。

HLS Tcl 中的 `m_axi_max_widen_bitwidth=64` 只是综合时允许的最大扩展上限，不代表当前导出的 IP 已经是 64 bit。QKV 和 Attention Out 的实际 `C_M_AXI_GMEM*_DATA_WIDTH` 需要以 `component.xml` 为准，目前为 32 bit。

对应报告 [attention_output_projection_csynth_axu9eg.rpt](../module/10_attention_out_proj/reports/attention_output_projection_csynth_axu9eg.rpt) 显示最大估算延迟约 0.518 s，只使用约 5 个 DSP。

### 4.3 RoPE：Prefill 被拆成大量小 IP 调用

`qwen_layer_run_rope_tokenwise()` 位于 [fpga_runtime.c](../llm_sd_workspace/llm_app/src/fpga_runtime.c)。当前实现对每个 token：

1. 从 cos/sin 表复制一行到 scratch；
2. 构造 token 级输入/输出 buffer；
3. 设置 `token_count=1`；
4. 调用一次 `op_rope_run()`。

因此 prompt 长度为 36 时，PS 每层会启动 36 次 RoPE，而不是一次提交 36 行。当前工程使用的 `qwen25_rope_bf16` IP 本身支持 `T=1..36`，所以第一步不应重写 RoPE 算法，而应先改 PS 调用方式和数据布局契约。

该 IP 的输出是 head-major：Q 为 `[B,A,T,D]`，K 为 `[B,K,T,D]`。批量调用后，不能继续把输出当作 token-major 再执行原来的 Q/K 转置，否则可能发生重复转置。实际生成 `qwen25_rope_bf16` 的 HLS 源码不在当前仓库的 `module/05_rope/hls/src/m5_rope.cpp` 中，实施前必须确认外部工程源码与板上 IP 的对应关系。

### 4.4 KV Cache：PL Direct 已开启，但 PS 仍然重复搬运

调度器默认开启 PL KV Direct，但完整层仍会执行：

- `qwen_layer_store_kv_shadow()`；
- `qwen_layer_transpose_kv_to_head_major()`；
- `qwen_layer_transpose_q_to_head_major()`；
- `op_kv_cache_update_run()` 内部的 compact staging copy。

相关代码在 [fpga_runtime.c](../llm_sd_workspace/llm_app/src/fpga_runtime.c) 和 [op_kv_cache.c](../llm_sd_workspace/llm_app/src/op_kv_cache.c)。

Decode 时 `token_count=1`，但 `op_kv_cache.c` 仍使用最大更新尺寸的 staging buffer，并执行固定范围的 memset/flush。这个问题对单 token 延迟尤其不利。

注意：不能简单把一次连续 flush 的长度改成 `token_count` 对应的字节数。staging buffer 为每个 KV head 保留固定最大 stride，第二个 head 位于另一段地址。正确做法是按 head 分段、按 Cache line 对齐 flush，或者同步修改 HLS 输入布局协议。

### 4.5 Cache flush、日志和 busy-poll

QKV、Attention Out 和 SwiGLU wrapper 都会在每次调用时处理输入、权重和输出 buffer：

- [op_qkv_projection.c](../llm_sd_workspace/llm_app/src/op_qkv_projection.c)
- [op_attention_out_proj.c](../llm_sd_workspace/llm_app/src/op_attention_out_proj.c)
- [op_swiglu_mlp.c](../llm_sd_workspace/llm_app/src/op_swiglu_mlp.c)

问题包括：

- 预加载权重每次被重复 flush；
- PL 写输出前无条件 flush 输出 buffer；
- `xil_printf` 位于算子热路径；
- PS 使用紧循环轮询 `AP_CTRL`；
- 不同算子没有统一的 buffer ownership 约定。

### 4.6 LM Head：词表循环串行

LM Head 代码位于 [lm_head_kernel.cpp](../module/16_lm_head_optional/hls/src/lm_head_kernel.cpp)。其结构是：

```text
for token_id = 0 .. 151935:
    accumulator = 0
    for hidden_index = 0 .. 895:
        accumulator += hidden * weight
    argmax
```

当前 HLS 报告 [lm_head_argmax_csynth.rpt](../module/16_lm_head_optional/reports/hls/lm_head_argmax_csynth.rpt) 的最大估算延迟约 5.489 s，实际板端约 11 s/token，与串行词表循环相符。

### 4.7 AXI 拓扑：多个 master 汇聚到单一 HP3

Vivado 脚本 [add_bf16_041011_swiglu_to_rms_kv_lmhead.tcl](../tools/add_bf16_041011_swiglu_to_rms_kv_lmhead.tcl) 将 QKV、Attention Out、Residual Add、SwiGLU 的多个 AXI master 接入：

```text
14 个 AXI master
       ↓
SmartConnect，NUM_SI=14，NUM_MI=1
       ↓
PS S_AXI_HP3_FPD
       ↓
PS DDR
```

当前 IP 是串行执行的，所以单纯拆 SmartConnect 不一定有收益。应先解决标量访存和 burst 问题，再用 AXI 性能计数器判断 HP3 是否成为瓶颈。

## 5. 优化总原则

### 5.1 优先优化数据流，再增加并行度

当前 QKV 和 Attention Out 的主要问题不是“并行度宏太小”，而是：

```text
低效权重布局
  → 非连续 DDR 访问
  → burst 利用率低
  → 计算单元等待数据
  → DSP 使用率很低
```

正确顺序是：

1. 确认权重布局；
2. 设计宽数据类型；
3. 让输入和权重形成连续 burst；
4. 在片上缓存 tile；
5. 再扩大累加器并行度；
6. 最后重新评估 DDR/HP 端口。

### 5.2 权重转置应该离线完成

推荐将 QKV 和 Attention Out 权重从：

```text
W[OUT][H]
```

转换为：

```text
WT[H][OUT_TILE][LANE]
```

例如每个 lane 为 BF16，32 个 lane 对应 512 bit。固定输入维度 `h` 时，`WT[h]` 就可以连续读取。

权重转置应该在模型导出或预加载阶段完成，而不是每次推理由 PS 进行转置。改变布局后必须同步修改：

- 模型权重导出脚本；
- `sd_weight_store.c` 的偏移和字节数；
- HLS kernel 的接口深度和访问顺序；
- 数值对齐脚本；
- Vivado/Vitis 使用的 IP 版本。

## 6. 分阶段优化方案

### P0：建立可信的性能基线

| 对象 | 当前问题 | 改进方向 |
|---|---|---|
| 版本 | bitstream、IP、HLS 工程和 ELF 可能不一致 | 固定版本组合，记录源码、权重和 bitstream 版本 |
| 计时 | 当前时间混合了 PS、PL、DDR、Cache 和日志 | 分开统计 PS preparation、PL execution、DDR transfer |
| AXI | QKV/Attention Out 的实际 M_AXI 为 32 bit；Tcl 的 64 bit 只是上限 | 用 component.xml、HLS 报告和 AXI Monitor 确认实际宽度、burst、stall |
| 测试 | Prefill 和 Decode 的时间特征不同 | 至少测试 `(1,1)`、`(36,1)`、`(36,8)` 三种输入 |

验收：重复测试误差小于 5%，关闭 `xil_printf` 后功能结果不变。

### 模块问题与改进方向

| 模块 | 主要问题 | 改进方向 | 优先级 |
|---|---|---|---|
| Embedding / RMSNorm | 当前不是已确认的主要耗时，主要关注独立调用和 DDR 中转 | 先保留现有实现；系统级阶段再考虑与相邻算子融合 | P0/P4 |
| RoPE | Prefill 按 token 启动 IP，PS 调用次数多；输出布局容易与后续模块不一致 | 使用 `T=prompt_len` 的 blockwise 调用；确认 head-major 契约；Decode 保持 `T=1` | P1 |
| KV Cache | Direct 路径仍保留 shadow、PS 转置和 staging copy；单 token 仍可能按固定 stride flush | 性能路径跳过 shadow；让 RoPE/QKV 直接输出目标布局；按 head 分段、按 Cache line flush | P1 |
| Cache/PS wrapper | 权重重复 flush，输出维护范围过大，热路径有日志和 busy-poll | 明确 buffer ownership；权重只初始化时 flush；只维护有效范围；关闭调试打印 | P0/P1 |
| QKV | `W[OUT][H]` 导致权重跨行访问；`OUT_PAR=4`；Q/K/V 分别读取 x；M_AXI 为 32 bit | 离线转置为 `WT[H][OUT_TILE]`；复用 x tile；使用 packed AXI；再参数化并行度和 QKV 融合 | P2 |
| QK Softmax / Attention Value | 当前未拆出纯 PL 与 DDR 时间，可能受中间转置和 KV 往返影响 | 先完成计时和布局确认；再考虑 tile、stream 和 KV direct | P0/P4 |
| Attention Out | 与 QKV 同构：权重跨行、x 重复读、`OUT_PAR=4`、M_AXI 为 32 bit | 采用转置权重、context tile、多累加器和宽接口；不要只改 `OUT_PAR` | P2 |
| Residual Add | 每个元素需要两次读和一次写，存在 DDR 中转 | 先保证对齐 burst；确认 DDR 瓶颈后再与 Attention Out/RMSNorm 融合 | P4 |
| SwiGLU | 已有 512 bit 和 tile 复用，但 BRAM 使用率高，仍有权重 flush 和格式转换 | 保留现有数据复用；通过 tile/stream 降低中间缓存；重新综合后再扩大并行度 | P3 |
| LM Head | 151936 个词表项串行执行 896 维点积；当前已关闭 logits 写回 | 按 vocab/hidden tile 打包；hidden 维并行；PL 内完成 argmax；保持 `write_logits=0` | P3 |
| AXI/DDR | 多个 master 汇聚到 HP3，可能存在带宽竞争 | 先用 AXI 计数器确认瓶颈，再考虑总线加宽、HP 分流或 PL DDR | P0/P4 |

### P1：低风险优化

- RoPE 改为 blockwise；
- KV Direct 路径移除性能路径上的 shadow 和重复转置；
- 建立统一的 Cache ownership。

### P2：重写 QKV 和 Attention Out

- 离线生成 `WT[H][OUT_TILE]` 权重布局；
- 使用 tile、数组分区和 packed 数据类型；
- 逐步提高 `OUT_PAR`，同时检查 achieved II、BRAM bank、FP32 累加器和时序；
- QKV 在资源允许时复用同一个 x tile，再考虑融合 Q/K/V。

仅定义 `struct WideBF16` 或设置 `m_axi_max_widen_bitwidth` 不能保证最终接口变宽，必须重新综合、打包 IP，并检查 `component.xml`。

### P3：优化 SwiGLU 和 LM Head

SwiGLU 以降低 BRAM 压力和保持现有 512 bit 数据复用为主；LM Head 以 vocab tile、hidden 并行和 PL 内 argmax 为主。

### P4：系统级融合

只有在 P1～P3 完成且确认 DDR 是瓶颈后，再考虑 Residual/RMSNorm/Attention/SwiGLU 的 stream 或融合，以及 HP 端口拆分。该阶段会改变 buffer ownership 和验证边界，不作为第一步。

## 7. 数值正确性验证

每次优化都保留逐层 A/B 对照，至少检查：QKV、RoPE 后 Q/K、KV Cache、Attention context/Out、SwiGLU、layer hidden 和 LM Head selected token。

每个张量记录：

- 最大绝对误差；
- 平均绝对误差；
- cosine similarity；
- 首个不一致层；
- 最终 selected token。

同时通过 CSim、C/RTL cosim 和板端测试，并分别覆盖 Prefill、Decode 和长序列。FP8/INT8 不能只用最终 token 判断。

## 8. FP8 的位置

FP8 不是当前首要瓶颈的直接修复手段。现有 QKV、Attention Out、SwiGLU 和 LM Head 的数据类型、权重格式和累加路径并不统一。

FP8 阶段需要同步修改：量化/导出工具、权重格式和 scale、`sd_weight_store.c` 偏移、HLS 解码与累加精度、PS/PL buffer 描述及逐层验收。

因此先完成 P1～P3，再使用 FP8/INT8 降低 DDR 流量和存储容量。

## 9. 推荐实施顺序与输出物

| 阶段 | 主要工作 | 主要输出 |
|---|---|---|
| P0 | 拆分 PS/PL/DDR 时间，冻结版本 | 性能基线、AXI 计数数据 |
| P1 | RoPE blockwise、KV 去 shadow、Cache ownership | 功能一致、单 token 延迟下降 |
| P2 | QKV/Attention Out 转置、tile 和宽接口 | 新权重布局、新 HLS IP、cosim 报告 |
| P3 | SwiGLU BRAM 优化、LM Head 并行 | HLS 报告、板端 token 延迟 |
| P4 | Stream、融合和 HP 端口优化 | 系统级数据流版本 |
| P5 | FP8/INT8 | 量化模型、scale 文件、精度报告 |

每阶段保留：源码版本、bitstream/ELF 版本、权重布局版本、测试 prompt、性能和数值结果。

## 10. 主要参考文件

### PS Runtime

- `llm_sd_workspace/llm_app/src/fpga_runtime.c`
- `llm_sd_workspace/llm_app/src/op_qkv_projection.c`
- `llm_sd_workspace/llm_app/src/op_attention_out_proj.c`
- `llm_sd_workspace/llm_app/src/op_kv_cache.c`
- `llm_sd_workspace/llm_app/src/op_lm_head.c`
- `llm_sd_workspace/llm_app/src/sd_weight_store.c`

### HLS / 集成

- `module/04_qkv_projection/hls/qkv_kernel.cpp`
- `module/10_attention_out_proj/hls/attention_output_kernel.cpp`
- `module/05_rope/README.md` 及外部 `qwen25_rope_bf16` 工程
- `module/08_qk_softmax/README.md` 及外部 `qwen25_attn_bf16` 工程
- `module/13_swiglu_mlp/hls/src/swiglu_mlp.cpp`
- `module/16_lm_head_optional/hls/src/lm_head_kernel.cpp`
- `tools/add_bf16_041011_swiglu_to_rms_kv_lmhead.tcl`
