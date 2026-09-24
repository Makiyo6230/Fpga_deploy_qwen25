# PS/PL 全模块架构设计与统一集成调试计划

> 本文件是对《PS_PL 实际代码分析与优化方案》的可执行修订版。  
> 目标工程：`D:\FPGA_PRO\llme_SDWeight_proj`  
> HLS/IP 源码：`D:\master\yan\LLM\code\Fpga_deploy_qwen25-github`  
> 本次仅做只读检查和方案设计，没有修改目标工程代码。

> 各模块的完整接口、算法、HLS 微架构、性能参数和单模块验证规范，已拆分到独立文档《PS_PL全模块详细设计说明书.md》。本文只保留架构、职责和统一集成调试安排。

## 1. 先用容易理解的语言说明核查结果

### 1.1 当前系统是怎么工作的

可以把当前系统理解成：

- **PS 是总调度员**：决定先运行哪个模块、地址是什么、什么时候启动下一步；
- **PL 中的每个 IP 是一台专用机器**：RMSNorm、QKV、RoPE、Attention、SwiGLU 等各做一道工序；
- **DDR 是中转仓库**：上一台机器把结果写进 DDR，下一台机器再从 DDR 读取；
- **KV Cache 放在 PL DDR**：用于保存以前 token 的 K、V，供后续 Attention 使用。

模型的正常计算顺序没有问题。真正的问题是，工序之间存在大量无效准备、重复搬运和固定长度计算，导致机器本身没有充分工作，PS 和内存反而花了很多时间。

### 1.2 原报告说对了什么

#### PS 确实在逐个模块等待

PS 启动一个 IP 后等待它完成，再启动下一个 IP。这个现象存在，但不能简单理解为“改成异步就会大幅加速”。同一层中的 QKV、Attention、SwiGLU 本来就有前后依赖，后一项必须等待前一项的结果。

真正可减少的是：启动开销、日志、缓存处理、PS 转置和不必要的数据回读。中断可以降低 CPU 占用，但不是第一性能杠杆。

#### RoPE 在 Prefill 时被重复启动

例如一次输入 36 个 token，当前做法近似于启动 RoPE 36 次，每次只处理 1 个 token。每次启动都要写寄存器、处理地址、等待完成和打印信息。

正确做法是一次告诉 RoPE：“从这个位置开始，连续处理 36 个 token”。Decode 本来只有 1 个 token，仍启动一次即可。

#### PS 确实在做本可避免的转置和复制

Q、K、V 在不同模块中使用的排列顺序不一致，PS 因而把结果复制到 shadow buffer，再进行 Q、K、V 转置。数据没有发生数学变化，只是重新排列，却要读一遍、写一遍、再处理缓存。

解决办法不是继续优化 PS 转置代码，而是统一所有模块的数据格式，让上一个模块写出的格式就是下一个模块需要的格式。

#### QKV、Attention Out、LM Head 的接口确实偏窄

这些 IP 的多个存储器接口实际只有 32 bit。可以理解为仓库有一条较宽的运输通道，但机器每次只搬很少的数据。

不过，扩大接口不能单独完成。权重文件也必须按照硬件一次读取多个数的方式重新排列，否则把接口改宽后，数据仍是不连续的，性能不会按位宽比例提高。

### 1.3 原报告遗漏了什么

#### Decode 的 SwiGLU 仍然计算 36 行

这是最重要的遗漏。生成新 token 时实际只有 1 行输入，但当前 SwiGLU 硬件固定按 36 行运行。PS 虽然把剩下 35 行补零，硬件仍然做完这些行的计算。

相当于只有 1 位乘客，却让一辆固定 36 座的车把 36 个座位逐个检查一遍。正确设计必须增加 `valid_rows`，Decode 传 1，Prefill 传实际 token 数。

RMSNorm 也存在同类问题，只是它的计算量比 SwiGLU 小，因此影响相对小，但也必须一起修正。

#### 权重被反复做缓存清理

权重从 SD 卡加载后就不再被 CPU 修改，理论上只需在加载完成时清理一次缓存。当前多个 wrapper 在每次调用前又对大块权重执行 cache clean。

仅 QKV、Attention Out 和 SwiGLU，合计约 29.8 MiB/层；24 层的一次完整步骤约产生 715 MiB 的重复缓存处理。这些操作不改变任何数据，却消耗大量 PS 时间和内存带宽。

#### 当前不是“DSP 不够”，而是芯片已经很难布下

实现报告显示：

- DSP 使用约 22.7%；
- BRAM 使用约 83.5%；
- CLB 占用约 97.4%。

因此不能只看到 DSP 还有空余，就直接增加大量并行乘法器。现在的主要限制是 BRAM、CLB 和布线空间。若先扩大并行度，HLS 报告可能看起来更快，但 Vivado 很可能无法放置或无法满足时序。

需要先把 Attention 保存的完整 K/V/权重矩阵和 SwiGLU 的完整中间矩阵改为分块计算，释放资源，然后再提高并行度。

### 1.4 原报告哪里需要纠正

#### 并不是所有模块都集中在 HP3

实际 Block Design 已经使用：

- HP0：RMS、RoPE、Attention、Embedding 等；
- HP1：KV Update 的 PS DDR 侧接口；
- HP2：LM Head；
- HP3：QKV、Attention Out、Residual、SwiGLU；
- PL DDR：K/V Cache。

所以“先把模块从 HP3 分流”不是第一任务。各模块当前大多顺序运行，同一时刻争用并不严重。应先减少无效流量、增大有效 burst、统一布局；只有性能计数器证明某个 HP 端口出现长期拥堵后，才调整映射。

#### 当前源码和运行文件不是一个清晰、可追溯的版本

目标 bitstream、XSA、ELF 与部分 HLS 报告的生成时间不同；HLS 仓库还存在未提交或未跟踪内容。即使修改正确，也可能因拿错 IP 或驱动而得到错误结果。

因此正式开发前必须冻结一套版本：源码、IP、bit、XSA、ELF、权重和测试数据都要有哈希，不能只说“使用当前最新版本”。

### 1.5 用一句话概括正确方向

不是先增加更多并行硬件，而是先做到：**只计算真实 token、权重只准备一次、模块之间不让 PS 倒手数据、Attention/SwiGLU 分块占用更少资源，然后再扩大接口和计算并行度。**

## 2. 统一目标：一次设计全部模块，完成后统一集成

本方案不采用“改完一个模块就往主工程里换一个”的方式。

采用以下组织方式：

1. 架构负责人先冻结全系统接口、数据格式、错误码和内存布局；
2. 各模块负责人基于同一版接口独立实现和验证；
3. 各模块在自己的 HLS 仿真和单 IP 环境中达到交付门槛；
4. 所有模块形成同一批次的 Release Candidate；
5. 汇总人一次性把这一批全部模块、PS 驱动、权重格式和调度逻辑集成到一个新工程版本；
6. 后续调试始终在这套完整系统上进行，通过统一调试点定位问题，不通过删除或逐个换回模块来调试。

这是一种“先统一设计、各自完成、整批集成”的方式。运行时仍要遵守模型本身的前后依赖，不能让 Attention 在 QKV 之前运行。

## 3. 系统范围：哪些模块都要纳入设计

### 3.1 生产链路模块

| 编号 | 模块 | 生产系统中的职责 |
|---|---|---|
| M00 | Host/TCP Protocol | 接收输入 token、推理参数，返回生成 token、状态和性能数据 |
| M01 | Scheduler/Runtime | 管理 Prefill、24 层计算、Decode、Final Head 和错误恢复 |
| M02 | IP Registry/Driver | 统一初始化所有 IP，检查 ABI，启动、超时、读取状态 |
| M03 | Memory/Buffer Manager | 分配中间缓冲区、管理所有权和 cache，检查越界与重叠 |
| M04 | SD Weight Store/Manifest | 加载权重、校验格式和哈希、提供各层权重描述符 |
| M05 | Token Embedding | token id 查表得到 `[T,896]` hidden states |
| M06 | RMSNorm | 复用同一个动态行数内核，承担 input norm、post norm、final norm |
| M07 | QKV Projection | 一次读取输入，计算 Q、K、V，并输出统一 head-major 格式 |
| M08 | RoPE | 对整个 token block 的 Q、K 施加旋转位置编码 |
| M09 | KV Cache Update | 把新的 K/V 写入 PL DDR 中相应层和相应位置 |
| M10 | GQA Attention Engine | 完成 GQA 映射、QK、causal mask、softmax、乘 V |
| M11 | Attention Out Projection | 把 Attention 结果投影回 hidden size |
| M12 | Residual Add | 复用同一个内核完成 Attention residual 和 MLP residual |
| M13 | SwiGLU MLP | gate、up、SiLU、逐元素乘、down projection |
| M14 | LM Head/Argmax | 计算词表分数、重复惩罚、argmax/top-k |
| M15 | Debug/Performance | 记录模块周期、字节、状态和阶段 CRC，不参与模型数学结果 |

### 3.2 现有旧模块的处理决定

| 现有模块/文件 | V2 决定 | 原因 |
|---|---|---|
| `op_gqa_repeat` / `module\07_gqa_repeat` | 不作为独立生产 IP | GQA head 映射由 M10 Attention 内部完成，避免生成重复 K/V |
| `op_attention_value` / `module\09_attention_value` | 不作为独立生产 IP | `softmax × V` 已并入 M10 的 online-softmax |
| `op_attention` | 由 M10 的统一驱动取代 | 防止旧 Attention 和新 QK/Softmax 路径同时存在 |
| `op_linear` | 仅保留软件参考/测试 | 生产 QKV、AttnOut、LM Head 使用各自优化内核 |
| `op_mlp`、`op_silu` | 仅保留软件参考/单元测试 | 生产功能由 M13 SwiGLU 完整承担 |
| BF16→FP16、FP32→BF16 独立转换 | 不进入生产快路径 | V2 全链路激活统一为 BF16，内部累加使用 FP32 |
| `99_fused_layer_optional` | 本次不进入生产版本 | 先完成统一 ABI 的离散模块；融合作为后续版本，不与本次重构混合 |

这些旧模块不是“没人处理”，而是已经明确决定：生产系统不再单独连接，保留为 reference 或兼容测试代码。

## 4. 所有模块必须共同遵守的接口标准

### 4.1 固定模型参数

| 参数 | 值 |
|---|---:|
| Transformer 层数 `L` | 24 |
| Hidden size `H` | 896 |
| Query heads `QH` | 14 |
| KV heads `KVH` | 2 |
| 每个 KV head 对应 Query heads | 7 |
| Head dimension `D` | 64 |
| MLP intermediate size `I` | 4864 |
| Vocabulary size `V` | 151936 |
| 最大 sequence length `S_MAX` | 2048 |
| 单次 Prefill block 最大 token 数 `T_MAX` | 64 |

`T_MAX=64` 是硬件单次处理上限，不代表输入只能有 64 个 token。更长输入由 Scheduler 分成多个 block，每个 block 都使用正确的 `start_pos`。

### 4.2 数值格式

- 模块间激活：BF16，小端存储；
- Embedding、Norm、QKV、Attention Out、SwiGLU、LM Head 权重：BF16；
- bias：BF16；
- RoPE cos/sin：BF16；
- 点积、均方、softmax 状态、MLP 输出累加：FP32；
- 模块输出：采用 round-to-nearest-even 转回 BF16；
- LM Head 最终 score：FP32；token id：uint32。

V2 不允许某个模块自行把外部激活改成 FP16。这样可以删除当前 SwiGLU 前后的格式转换和额外缓冲。

### 4.3 统一数据布局

| 数据 | 布局 | 连续维度 |
|---|---|---|
| Hidden/Residual/Norm/Attention 输出 | `[token][hidden]` | hidden |
| Q | `[q_head][token][head_dim]` | head_dim |
| K、V block | `[kv_head][token][head_dim]` | head_dim |
| K/V Cache | `[layer][kv_head][sequence][head_dim]` | head_dim |
| RoPE cos/sin | `[position][head_dim]` | head_dim |
| QKV packed weight | `[output_tile][input_hidden][lane]` | lane |
| Attention Out packed weight | `[output_tile][input_hidden][lane]` | lane |
| SwiGLU gate/up weight | `[intermediate_tile][input_hidden][lane]` | lane |
| SwiGLU down weight | `[output_tile][intermediate][lane]` | lane |
| Embedding/LM Head 共享权重 | `[vocab][hidden_tile][lane]` | lane |

基准设计在 PS DDR 接口采用 128-bit beat，即 8 个 BF16 为一组，`lane=8`。PL DDR 的 KV 端口宽度与 MIG 原生用户接口一致，不通过 PS 做宽度转换。

所有 buffer：

- 起始地址至少 64-byte 对齐；
- 有效字节数由 `valid_rows` 和布局计算，不用最大 buffer 大小代替；
- 生产路径禁止 Q/K/V layout 临时转置；
- 模块不得读写声明范围之外的 padding。

### 4.4 统一控制接口

每个 HLS IP 使用一个 AXI4-Lite 控制口，保留标准 `ap_start/ap_done/ap_idle/ap_ready`。此外必须具备以下逻辑字段：

| 字段 | 方向 | 含义 |
|---|---|---|
| `abi_version` | 输入 | PS 期望的 ABI 版本；当前设计为 2 |
| `job_id` | 输入 | 本次调用编号，用于日志和错误追踪 |
| `valid_rows` | 输入 | 本次真实 token 数，范围 1～64；不适用模块也必须有等价长度参数 |
| `flags` | 输入 | debug CRC、snapshot、causal、write_logits 等模块开关 |
| `status_code` | 输出 | 统一错误码 |
| `processed_rows` | 输出 | 实际完成的 token 数 |
| `perf_cycles` | 输出 | 从开始读取到最后写回的硬件周期数 |
| `output_crc` | 输出 | Debug 模式下的输出 CRC；生产可关闭计算 |

模块特有的地址、维度、位置、layer id 等参数在各模块章节定义。寄存器实际偏移由 HLS 打包后生成，驱动只能使用生成的 `*_hw.h`，禁止在 runtime 中手写魔数偏移。

### 4.5 统一状态码

| 状态码 | 含义 |
|---:|---|
| 0 | OK |
| 1 | ABI 版本不匹配 |
| 2 | 行数或维度非法 |
| 3 | 地址未按要求对齐 |
| 4 | 地址范围越界 |
| 5 | 数据布局或权重格式不匹配 |
| 6 | layer id 非法 |
| 7 | token id 非法 |
| 8 | 不允许的输入/输出地址重叠 |
| 9 | 数值异常，例如 softmax 分母无效 |
| 10 | PS 驱动等待超时 |

任何模块出现非 0 状态后，Scheduler 必须停止当前 token，记录 `job_id/module_id/layer_id/status`，不能继续把错误输出送给下一模块。

### 4.6 Cache 和 buffer 所有权

只允许四类状态转换：

| 原状态 | 下一使用者 | 动作 |
|---|---|---|
| CPU_DIRTY | PL_READ | clean 有效范围 |
| PL_WRITTEN | CPU_READ | invalidate 有效范围 |
| PL_WRITTEN | PL_READ | 不做 cache 操作，只等待前一 IP 完成 |
| IMMUTABLE_WEIGHT | PL_READ | 权重装载后 clean 一次，运行期不再 clean |

模块 wrapper 不再自行清理完整 buffer；所有权转换由 M03 Memory/Buffer Manager 统一执行。

## 5. 每个模块的接口和算法设计

以下原型是冻结逻辑接口。最终 HLS 函数可因 `ap_uint<128>` 打包采用不同 C++ 类型，但参数含义、布局和行为不得变化。

### M00：Host/TCP Protocol

#### 接口

输入命令：

- `LOAD_MODEL(manifest_id)`；
- `RUN_PREFILL(token_ids, token_count)`；
- `RUN_DECODE(max_new_tokens, sampling_config)`；
- `GET_STATUS(job_id)`；
- `GET_PERF(job_id)`；
- `ABORT(job_id)`；
- `GET_BUILD_INFO()`。

输出至少包含：协议版本、build manifest hash、job id、状态码、生成 token、每阶段时间和首个失败模块。

#### 处理规则

1. 先检查协议长度、CRC、token_count 和配置范围；
2. 命令转换为 Scheduler job，不直接调用某个 `op_*`；
3. 一个推理 job 未完成时拒绝破坏同一模型状态的第二个 job；
4. 网络断开不允许留下半更新 KV Cache，Scheduler 要把会话标为 invalid；
5. 性能日志使用二进制定长结构保存，最后按需返回，不在模块运行中逐行打印。

#### 验收

- 错包、截断包、重复 job、断线、超长输入均能返回明确错误；
- 网络日志关闭时不改变模型结果和硬件运行时间。

### M01：Scheduler/Runtime

#### 输入/输出

输入：token ids、Prefill 长度、Decode 参数、model/session handle。  
输出：selected token、score、状态、性能记录。

#### Prefill 算法

```text
token_ids
  → M05 Embedding
  → 对 layer=0..23：
       residual0 = layer_input
       M06 RMSNorm(input norm)
       M07 QKV
       M08 RoPE(block)
       M09 KV Cache Update(start_pos, valid_rows)
       M10 Attention(cache_len = start_pos + valid_rows)
       M11 Attention Out
       M12 Residual Add(residual0, attention)
       residual1 = add1_output
       M06 RMSNorm(post norm)
       M13 SwiGLU
       M12 Residual Add(residual1, mlp_output)
  → 取最后一个有效 token
  → M06 Final RMS
  → M14 LM Head/Argmax
```

Prefill 超过 64 token 时分 block；每个 block 的 `start_pos` 递增，KV Cache 不能在 block 之间清空。

#### Decode 算法

Decode 使用相同链路，唯一变化是：

- `valid_rows=1`；
- `start_pos=当前 cache_len`；
- RoPE 位置为该 token 的绝对位置；
- M10 的 `cache_len=start_pos+1`；
- LM Head 得到下一 token 后更新 history bitmap。

#### 调度要求

- 每次启动前检查前一模块 `status_code=0`；
- 使用统一超时表，不允许无限轮询；
- 隐藏状态使用两个 `[64,896]` ping-pong buffer；
- 中间 Q/K/V/Attention buffer 全程保持 PL-owned；
- Debug 快照由 M15 控制，不在正常路径复制 shadow。

#### 验收

- T=1、36、64 以及跨 block 输入均通过；
- 任意模块注入错误时立即停止，错误定位准确；
- Prefill 与 Decode 共用同一套模块和驱动，不维护两套算法分支。

### M02：IP Registry/Driver

#### 接口

每个 IP 注册项包含：

```text
module_id, name, base_addr, irq_id, abi_version,
init(), configure(job), start(), wait(timeout), read_status(), reset()
```

#### 设计

- 系统启动时一次性初始化全部 V2 IP；
- 读取/验证每个 IP 的 ABI 和 build id；
- 启动前只写本次改变的地址和 scalar 参数；
- `wait()` 支持中断和轮询 fallback；
- 超时后先记录寄存器快照，再对该 IP soft reset；
- 驱动不执行权重加载、转置或完整 cache clean。

#### 验收

- 系统上电后一次报告所有模块版本；
- 地址错误、未完成、超时和异常中断均有可重复测试。

### M03：Memory/Buffer Manager

#### 管理对象

- hidden ping/pong；
- norm、Q raw/K raw、Q rope/K rope、V；
- attention、projection、MLP 输出；
- Debug snapshot；
- PL DDR K/V Cache；
- immutable 权重区。

#### 描述符

```c
buffer_desc {
    uint64_t phys_addr;
    uint32_t capacity_bytes;
    uint32_t valid_offset;
    uint32_t valid_bytes;
    uint16_t layout_id;
    uint8_t  dtype;
    uint8_t  owner;
    uint32_t generation;
    uint32_t flags;       // immutable, debug, pl_ddr...
}
```

#### 算法

1. 初始化时按最大尺寸静态分配，64-byte 对齐；
2. 每个 job 根据 `valid_rows` 计算 `valid_bytes`；
3. 启动模块前验证输入输出不越界、不发生禁止的地址重叠；
4. 根据所有权表执行 range clean/invalidate；
5. 模块完成后更新输出 owner 和 generation；
6. Debug 构建在 buffer 前后加入 canary，完整推理后检查。

#### 验收

- cache 操作字节可统计；
- immutable 权重在一次推理中重复 clean 字节为 0；
- 故意设置越界或重叠地址时，IP 启动前即被拒绝。

### M04：SD Weight Store/Manifest

#### 接口

```text
load_model(manifest_path)
get_embedding_weight()
get_layer_weight(layer_id, weight_kind)
get_final_norm_weight()
get_lm_head_weight()
verify_all()
```

#### V2 manifest 必填项

- `format_version=2`；
- 模型常量 H/QH/KVH/D/I/V/L；
- 每个文件的 dtype、layout_id、pack_lanes、bytes、SHA256；
- 目标 IP ABI 版本；
- Embedding 与 LM Head 是否共享同一权重；
- 地址对齐和层 stride。

#### 加载算法

1. 先解析 manifest，检查模型尺寸和 ABI；
2. 按声明地址加载文件；
3. 检查文件长度和 SHA256；
4. 对加载后的有效范围 clean 一次；
5. 标记为 `IMMUTABLE_WEIGHT`；
6. 全部成功后才把 model handle 标记为 READY。

任何文件失败都不能让 Scheduler 使用半套权重。

### M05：Token Embedding

#### 逻辑接口

```c
embedding_v2(
    ids_u32,                 // [T]
    embedding_weight_bf16,   // [V][H]
    hidden_out_bf16,         // [T][H]
    valid_rows, H, V,
    abi_version, job_id, flags,
    status_code, processed_rows, perf_cycles, output_crc);
```

#### 算法

对每个 token：

1. 检查 `0 <= id < V`；
2. 计算权重行地址 `base + id × H × 2`；
3. 按 128 bit 连续 burst 读取 8 个 BF16；
4. 原样写入 `[token][hidden]` 输出。

Embedding 不进行数学计算，不需要把整个词表搬到片上。

#### 验收

- 覆盖 id=0、V-1、重复 token 和非法 token；
- 输出逐 bit 等于权重表对应行；
- T=1/36/64 均只写有效范围。

### M06：动态 RMSNorm

#### 逻辑接口

```c
rmsnorm_v2(
    x_bf16, weight_bf16, y_bf16, // x/y [T][H], weight [H]
    valid_rows, H, eps,
    norm_role,                    // INPUT_NORM/POST_NORM/FINAL_NORM
    abi_version, job_id, flags,
    status_code, processed_rows, perf_cycles, output_crc);
```

同一个 IP 被所有层的两处 RMSNorm 和最后 Final RMS 重复使用。`norm_role` 只用于统计，不改变数学公式。

#### 算法

对每个有效 token：

1. 以 FP32 计算 `sum(x[h]^2)`；
2. `inv_rms = rsqrt(sum/H + eps)`；
3. `y[h] = BF16_RNE(x[h] × inv_rms × weight[h])`。

硬件循环上限必须是 `valid_rows`，不能通过给剩余行补零继续计算 64 行。

#### HLS 设计

- 128-bit 输入/权重/输出；
- hidden 维 8-lane 读取；
- FP32 reduction tree；
- weight 可分块缓存，不能为每个 token 从 DDR 重复读取不必要的数据；
- Final RMS 传 `valid_rows=1`。

#### 验收

- T=1、36、64 的 `processed_rows` 完全一致；
- 零向量、极大/极小值、不同 eps 均无 NaN；
- 与 FP32 reference 的误差达到规定阈值。

### M07：QKV Projection

#### 逻辑接口

```c
qkv_projection_v2(
    x_bf16,                   // [T][H]
    w_qkv_packed_bf16,        // [O_TILE][H][LANE], O=Q+K+V=1152
    bias_qkv_bf16,            // [1152]
    q_raw_bf16,               // [QH][T][D]
    k_raw_bf16,               // [KVH][T][D]
    v_bf16,                   // [KVH][T][D]
    valid_rows, H, QH, KVH, D,
    layout_id, pack_lanes,
    abi_version, job_id, flags,
    status_code, processed_rows, perf_cycles, output_crc);
```

输出通道顺序固定为：Q 0～895、K 896～1023、V 1024～1151。

#### 权重布局

数学上的权重是 `[output][input]`。文件中保存为：

```text
[output_tile][input_hidden][lane]
output = output_tile × 8 + lane
```

这样一个 128-bit beat 正好提供 8 个并行输出通道在同一个 input hidden 位置上的权重。

#### 算法

1. 按 token 和 input tile 读取 x；
2. 同一份 x tile 同时用于 Q、K、V 输出累加；
3. 8 个输出通道并行 FP32 MAC；
4. 加 bias，转换 BF16；
5. 根据输出编号直接写到 QH/KVH head-major 地址，不再由 PS 转置。

#### 验收

- Q/K/V 三个输出分别与 reference 对比；
- 权重 layout id 错误时拒绝启动；
- 实际 AXI 以长 burst 为主；
- 资源/性能扫描 8-lane 为基准，只有完整实现资源允许时才评估 16/32-lane。

### M08：Block RoPE

#### 逻辑接口

```c
rope_v2(
    q_raw_bf16, k_raw_bf16,
    cos_bf16, sin_bf16,
    q_rot_bf16, k_rot_bf16,
    valid_rows, position_base,
    QH, KVH, D, max_position,
    abi_version, job_id, flags,
    status_code, processed_rows, perf_cycles, output_crc);
```

布局保持：Q `[QH][T][D]`，K `[KVH][T][D]`。

#### 算法

一次调用处理整个 block。对 token `t` 使用绝对位置 `position_base+t` 的 cos/sin；对每个 head 和维度对执行 Qwen2.5 使用的 rotate-half 公式。

模块必须检查：

- `position_base + valid_rows <= max_position`；
- D 为 64 且满足偶数配对；
- 输入输出布局 id 正确。

#### 验收

- Prefill 36 token 只启动一次；
- position 0、35、63、64、2047 均通过；
- Q 和 K 分别与软件 RoPE 结果比较；
- 输出直接供 M09/M10 使用，PS 不转置、不保存 shadow。

### M09：KV Cache Update

#### 逻辑接口

```c
kv_cache_update_v2(
    k_new_bf16, v_new_bf16,       // [KVH][T][D]
    pl_k_cache_bf16, pl_v_cache_bf16,
    layer_id, start_pos, valid_rows,
    L, KVH, D, S_MAX,
    abi_version, job_id, flags,
    cache_len_after, status_code,
    processed_rows, perf_cycles, output_crc);
```

#### 地址计算

```text
index = (((layer_id × KVH + kv_head) × S_MAX + sequence_pos) × D + d)
sequence_pos = start_pos + token
```

#### 算法

1. 检查 layer 和 position 范围；
2. 对每个 KV head、每个有效 token，按连续 D=64 写 PL DDR；
3. 不生成 14-head 重复 K/V；GQA 映射由 M10 内部完成；
4. 不清零 64-token 固定 staging，不写无效位置；
5. 返回 `cache_len_after=start_pos+valid_rows`。

#### 验收

- layer 0/23、position 0/2047、T=1/64；
- 跨 64-token 边界写入正确；
- 未更新位置保持原值；
- Debug CRC 只覆盖本次写入范围。

### M10：GQA Attention Engine

#### 逻辑接口

```c
attention_v2(
    q_rot_bf16,                   // [QH][T][D]
    pl_k_cache_bf16, pl_v_cache_bf16,
    attention_out_bf16,           // [T][H]
    layer_id, query_position_base,
    valid_rows, cache_len,
    QH, KVH, D, S_MAX,
    scale_fp32, causal,
    abi_version, job_id, flags,
    status_code, processed_rows, perf_cycles, output_crc);
```

生产接口不再输出完整 `attn_weights`。

#### GQA 映射

```text
kv_head = q_head / 7
```

K/V 不复制成 14 份。每次读取一个 KV head 的 tile，并用于对应 7 个 query heads。

#### Online-softmax 算法

KV Cache 按 64 或 128 token 分 tile。对每个 query 保存：

- 当前最大值 `m`；
- 当前指数和 `l`；
- 当前加权输出 `o[64]`。

对每个 KV tile：

1. 计算 `score = dot(q,k) × scale`；
2. 对未来位置应用 causal mask；
3. 求本 tile 最大值并与历史最大值合并；
4. 按新的最大值重缩放历史 `l/o`；
5. 累加本 tile 的 `exp(score-m)` 和 `exp(score-m)×v`；
6. 所有 tile 完成后输出 `o/l`。

这样不需要保存完整 `[T,cache_len]` score/weight 矩阵，也不需要把完整 K/V 搬进 BRAM。

#### HLS 设计

- KV tile 从 PL DDR 连续 burst 读取；
- 同一个 KV tile 复用于 7 个 query heads；
- FP32 维护 `m/l/o`；
- `flags.DEBUG_ATTENTION_SNAPSHOT` 仅允许输出指定 query/head 的小片段，不能恢复全量 weight 输出；
- tile size 由实现资源结果在 64/128 中选择，ABI 不随 tile size 改变。

#### 验收

- cache_len=1、36、64、65、2048；
- Prefill causal mask 和 Decode 全历史访问正确；
- online-softmax 与非分块 FP32 reference 对比；
- 全负 score、极端值、tile 边界无 NaN/Inf；
- 综合后不再存在完整 `36×2048` attention weight BRAM。

### M11：Attention Out Projection

#### 逻辑接口

```c
attention_out_v2(
    attention_bf16,          // [T][H]
    weight_packed_bf16,      // [OUT_TILE][H][LANE]
    output_bf16,             // [T][H]
    valid_rows, H,
    layout_id, pack_lanes,
    abi_version, job_id, flags,
    status_code, processed_rows, perf_cycles, output_crc);
```

#### 算法

- 8 个输出通道并行；
- 输入 tile 在片上复用；
- FP32 累加后 BF16 RNE；
- 输入和输出均 `[T,H]`，不需要任何转置；
- 权重 layout 与 QKV 的 output-tile 规则一致。

#### 验收

- T=1/36/64；
- 权重布局错误能够检测；
- 输出直接送 M12，不发生 CPU cache 操作。

### M12：Residual Add

#### 逻辑接口

```c
residual_add_v2(
    a_bf16, b_bf16, y_bf16, // [T][H]
    valid_rows, H, residual_role,
    abi_version, job_id, flags,
    status_code, processed_rows, perf_cycles, output_crc);
```

`residual_role` 为 `ATTENTION_RESIDUAL` 或 `MLP_RESIDUAL`，只用于统计。

#### 算法

128-bit 读取 a、b，各 lane 转 FP32 相加，再转 BF16 写出。第一版禁止输入/输出地址重叠，使用 hidden ping-pong buffer，避免不同 HLS 版本下的原地覆盖风险。

#### 验收

- 正负数、零、最大 BF16、舍入边界；
- T=1/64；
- 两处 residual 使用同一 IP、同一数学行为。

### M13：动态、分块 SwiGLU MLP

#### 逻辑接口

```c
swiglu_v2(
    x_bf16,                   // [T][H]
    w_gate_packed_bf16,       // [I_TILE][H][LANE]
    w_up_packed_bf16,         // [I_TILE][H][LANE]
    w_down_packed_bf16,       // [OUT_TILE][I][LANE]
    y_bf16,                   // [T][H]
    valid_rows, H, I,
    layout_gate_up, layout_down, pack_lanes,
    abi_version, job_id, flags,
    status_code, processed_rows, perf_cycles, output_crc);
```

不再使用固定 `T=36`，不再要求 PS 把 BF16 转 FP16，也不输出 FP32 大 buffer。

#### 数学算法

```text
gate = x × W_gate^T
up   = x × W_up^T
mid  = SiLU(gate) × up
y    = mid × W_down^T
```

所有矩阵乘法 FP32 累加，最终 y 输出 BF16。

#### 分块算法

建议初始参数：`ROW_TILE=4`、`I_TILE=64`、`OUT_LANE=8`。

1. 取最多 4 个有效 token；Decode 时自然只有 1 个；
2. 对一个 intermediate tile 计算 gate/up；
3. 立即计算 SiLU 和逐元素乘，形成小型 `mid_tile[ROW_TILE][I_TILE]`；
4. 用该 mid tile 更新 `out_acc[ROW_TILE][H]`；
5. 进入下一 intermediate tile，覆盖旧 mid tile；
6. 所有 I tile 完成后把 out_acc 转 BF16 写出。

不再保存完整 `[64,4864]` gate/up/mid 数组。

SiLU 定义固定为 `x/(1+exp(-x))`。若使用 LUT/分段近似，必须在模块交付物中给出最大误差和全范围测试，不能由模块负责人自行改变近似而不更新 ABI/build 信息。

#### 验收

- Decode `valid_rows=1` 时 `processed_rows=1`，不得访问其余 63 行；
- T=1/36/64 与 reference 对比；
- gate/up/SiLU/mid 可通过 Debug 构建的小 tile snapshot 检查，生产 IP 不提供四个完整中间输出口；
- BRAM 和 CLB 达到全系统资源预算。

### M14：LM Head、重复惩罚和 Argmax

#### 逻辑接口

```c
lm_head_v2(
    hidden_bf16,              // [H]，最后一个 token 的 Final RMS 输出
    embedding_lm_weight_bf16, // [V][H_TILE][LANE]
    history_bitmap_u32,       // ceil(V/32)
    optional_logits_bf16,     // 仅 Debug write_logits=1 使用
    H, V, write_logits,
    enable_repetition_penalty, repetition_penalty,
    abi_version, job_id, flags,
    selected_token_u32, selected_score_fp32,
    status_code, perf_cycles, output_crc);
```

Embedding 和 LM Head 使用相同的 `[vocab][hidden]` 权重布局，从而可以共享权重文件和 DDR 区域。

#### 算法

对每个 vocab row：

1. 沿 hidden 维按 8 个 BF16/beat 连续读取；
2. 计算 FP32 dot product；
3. 若 token 在 history 中，按既定规则应用 repetition penalty：负分乘 penalty，非负分除 penalty；
4. 与当前最大 score 比较，保存 token id；
5. 生产模式不写完整 logits；Debug 模式可写，用于结果核对。

#### 验收

- token 0、V-1、并列最大值的 tie-break 规则固定；
- penalty 开/关及正负分数都与软件实现一致；
- `write_logits=0` 时 logits buffer 不发生写流量；
- 工程性能关口为 `<1 s/token`，若未达到，必须提供实际 HP2 吞吐和 stall 证据。

### M15：Debug/Performance

#### 设计目标

完整集成后不能靠“拆掉一个模块”定位问题，因此必须在统一版本中预留轻量调试能力。

#### 接口和记录项

每次模块调用写一条定长记录：

```text
job_id, module_id, layer_id, start_cycle, end_cycle,
valid_rows, bytes_read, bytes_written, status_code,
input_crc, output_crc
```

Debug snapshot 使用一块预分配缓冲区，由 PS 指定：

- 抓取哪个 `job/layer/module/tensor`；
- 抓取 offset 和 length；
- 每次最多抓取有限字节，禁止默认复制完整中间张量。

#### 阶段检查点

统一集成测试至少记录：

1. Embedding 输出；
2. Input RMS；
3. Q/K/V raw；
4. Q/K RoPE；
5. KV Cache 本次写入区；
6. Attention 输出；
7. Attention Out；
8. Attention Residual；
9. Post RMS；
10. SwiGLU 输出；
11. MLP Residual；
12. Final RMS；
13. LM Head selected token/score。

生产构建关闭 snapshot，只保留周期、状态和必要计数器。

## 6. PS DDR、PL DDR 和 AXI 连接设计

### 6.1 保持现有大方向

第一版统一集成保持当前 HP 分组，减少系统级变量：

| 接口组 | 模块 |
|---|---|
| HP0 | Embedding、RMSNorm、RoPE、Attention 的 Q/输出侧 |
| HP1 | KV Update 的输入/控制侧 |
| HP2 | LM Head |
| HP3 | QKV、Attention Out、Residual、SwiGLU |
| PL DDR MIG | K Cache、V Cache |

所有 PS DDR 数据口以 128 bit 为基准；模块内部可以构建更宽的并行计算结构，但顶层宽度要与实际互连方案一致，避免没有收益的多级 width converter。

### 6.2 并发和仲裁

本模型同一层的主要模块有数据依赖，第一版不强求多个大计算 IP 并发。SmartConnect 的重点配置是：

- 足够的 outstanding；
- 长 burst 不被不必要拆分；
- 地址宽度覆盖实际物理地址；
- PL DDR Attention 读取和 KV Update 写入顺序正确；
- Debug 端口不能抢占生产带宽。

只有完整系统 AXI 计数显示某端口长期接近饱和，才在下一版调整 HP 映射。

## 7. 各模块负责人的统一交付标准

所有模块负责人必须使用同一版 `architecture_contract_v2`。任何人不得只提交一个 IP 压缩包。

每个模块的交付包必须包含：

1. HLS 源码和可重复执行的 build script；
2. C test、C/RTL cosim test；
3. 覆盖 T=1 和 T=64 的真实尺寸测试向量；
4. 软件 reference 和 golden output；
5. 打包后的 IP 与 `component.xml`；
6. 生成驱动和 `*_hw.h`；
7. `module_manifest.json`：ABI、layout、dtype、端口宽度、时钟、文件哈希；
8. HLS latency/II/resource 报告；
9. 单 IP implementation 的 WNS、CLB、BRAM、DSP；
10. 板上或 AXI VIP 带宽记录；
11. 已知限制和失败用例；
12. 模块负责人签字的交付检查表。

### 7.1 进入统一集成批次的门槛

一个模块只有同时满足以下条件才进入同一批 Release Candidate：

- ABI version=2；
- 所有布局 id 与本文件一致；
- C test 和 RTL cosim 全通过；
- 错误输入测试通过；
- 无固定 36/64 行的无效计算；
- 不读写 padding；
- 单 IP 时序通过；
- 资源没有超过给定预算；
- 交付包哈希完整。

任意模块未达到门槛，则整个批次不进入主工程集成。汇总人不负责在集成现场替模块负责人修算法。

## 8. 汇总人的一次性集成实施计划

以下计划严格按照“全部模块完成后统一集成”，不采用逐个模块替换主工程。

### 阶段 I：收件和冻结，不改主工程

汇总人建立一张总交付矩阵：

| 检查项 | 每个模块都必须有 |
|---|---|
| IP 包及 SHA256 | 是 |
| ABI/layout manifest | 是 |
| 驱动 | 是 |
| golden vectors | 是 |
| HLS/implementation 报告 | 是 |
| 负责人签字 | 是 |

汇总人运行自动检查：

- 是否所有 ABI 都为 2；
- 同名 layout id 的定义是否完全一致；
- 端口宽度、地址宽度、时钟目标是否匹配；
- 模块资源相加是否明显超过器件容量；
- IP 名称和版本是否冲突；
- manifest 哈希是否匹配实物。

全部通过后冻结 `RC1_bundle`，冻结后不允许某个负责人私下替换其中一个 IP。

### 阶段 II：创建独立完整集成版本

汇总人在目标工程副本或独立版本分支中一次性完成：

1. 导入 RC1 的全部 V2 IP repository；
2. 在同一个 Block Design 中替换所有生产模块；
3. 按第 6 章同时连接 HP0～HP3 和 PL DDR；
4. 一次性生成完整地址表、中断表和时钟/复位网络；
5. 加入全套 M15 调试/性能寄存器；
6. 完整 Validate Design；
7. 生成 wrapper、综合、实现和 bitstream；
8. 导出与该 bitstream 唯一绑定的 XSA；
9. 一次性合入 V2 PS runtime、全部驱动、buffer manager 和 manifest loader；
10. 生成与 XSA 唯一绑定的 ELF；
11. 导出全部 V2 权重，而不是混用 V1/V2 文件。

这里不是先接 QKV 测一下、再接 RoPE；第一次 V2 Block Design 就包含所有 V2 生产模块。

### 阶段 III：静态集成检查

上板前汇总人完成：

- 所有 AXI 地址不重叠；
- 所有 master 能访问其目标 DDR 区域；
- 中断号唯一；
- 时钟频率均为设计值，跨时钟域路径有明确 converter；
- reset 极性和释放顺序一致；
- 数据宽度转换只出现在设计允许的位置；
- 综合/实现无 critical warning；
- 100 MHz 全局时序通过；
- 全系统目标：CLB 占用小于 85%，BRAM 小于 70%，并保留调试逻辑余量。

若资源或时序不通过，不在集成工程中临时降低某个模块参数。汇总人输出拥塞/资源证据，由对应模块负责人修订后形成完整 `RC2_bundle`，再整批重建。

### 阶段 IV：上板基础检查——全部模块同时存在

1. 验证 PS DDR、PL DDR、时钟和复位；
2. M02 枚举所有模块，逐一读取 ABI/build id；
3. 检查所有模块均 idle，无异常中断；
4. 对 PS DDR 和 PL DDR 做不破坏权重区的内存测试；
5. 加载整套 V2 权重并校验 SHA256；
6. 调用每个模块的非法参数自检，确认状态码通路；
7. 运行一次完整的 T=1 全链路 smoke test。

第 6 步可以依次向所有模块发送自检命令，但模块始终都已经存在于同一个完整 bitstream 中，不是逐个加入工程。

### 阶段 V：完整链路功能调试

#### 用例 A：单 token、单层诊断模式

Scheduler 仍走完整模块链路，但设置 `layer_limit=1` 的测试模式，并开启全部阶段 CRC。这样检查的是同一套完整系统和同一套驱动，只是缩短循环次数。

比较顺序：Embedding → RMS → QKV → RoPE → KV → Attention → AttnOut → Add → RMS → SwiGLU → Add → Final RMS → LM Head。

汇总人一次收集所有阶段 CRC，与 golden 表对比。第一个不一致的阶段就是主要故障边界。

#### 用例 B：36-token Prefill、24 层

- 所有模块使用真实层数和真实权重；
- 检查每层 13 个阶段 CRC；
- 确认 RoPE 每层只启动 1 次；
- 确认每层 KV 写入区间正确；
- 确认 PS transpose/shadow 字节数为 0。

#### 用例 C：Prefill + 1 个 Decode token

- Decode 所有支持行数的模块必须报告 `processed_rows=1`；
- 检查 cache_len 从 N 变成 N+1；
- 检查 LM Head token 和 score；
- 检查权重重复 cache clean 字节为 0。

#### 用例 D：跨 block 和长上下文

- 输入 65、128 token；
- Decode 到 position 2047；
- 检查 RoPE 绝对位置、causal mask、KV 地址和在线 softmax tile 边界。

### 阶段 VI：统一问题定位方法

发现错误时不从 Block Design 删除模块，也不切回旧 IP。汇总人按以下顺序定位：

1. 检查出错模块的输入 CRC 是否与 golden 一致；
2. 输入 CRC 错误：向前找第一个错误阶段；
3. 输入 CRC 正确、输出 CRC 错误：记录该模块寄存器、地址、valid_rows 和 output snapshot；
4. 把同一输入 snapshot 交给模块负责人，在其 HLS testbench 重放；
5. 模块负责人提交修订后的完整交付包；
6. 所有修订重新组成下一批 RC，汇总人重建完整系统；
7. 回归所有旧用例，不能只验证刚修复的模块。

这样汇总人负责系统证据和边界定位，模块负责人负责模块内部算法，不会在集成工程里形成不可追溯的临时修改。

### 阶段 VII：性能调试

功能全通过后再关闭 snapshot，保留性能计数器，按以下顺序分析：

1. 记录 Prefill 和 Decode 的全链路时间；
2. 读取每模块 `perf_cycles`，区分硬件执行和 PS 准备时间；
3. 检查 cache clean/invalidate 字节；
4. 检查各 HP 和 PL DDR 的读写吞吐、burst 长度和 stall；
5. 检查模块是否计算了无效行；
6. 检查 LM Head 是否写了完整 logits；
7. 只有确定瓶颈属于计算、带宽、仲裁或 PS 后，才把证据交给对应负责人。

阶段性能门槛：

- 运行期权重重复 clean 为 0；
- 36-token RoPE 每层启动一次；
- Decode RMS/SwiGLU 等模块只处理 1 行；
- fast path 的 PS 转置和 shadow copy 为 0；
- LM Head 不写完整 logits，目标小于 1 s/token；
- QKV、Attention Out 相对旧版各达到至少 4 倍板级加速，或有明确 AXI 证据说明限制；
- 连续 5 次运行模块时间变异系数小于 5%。

### 阶段 VIII：稳定性和发布

- 连续生成和多轮会话压力测试；
- KV Cache 清理、会话重启和异常中止测试；
- 网络断连恢复；
- 至少一次冷启动完整加载；
- Debug 与 Release 结果一致；
- 发布包绑定 bit、XSA、ELF、权重、manifest、PS 源码和全部 IP 哈希；
- 发布后禁止单独替换其中一个文件。

## 9. 汇总人的调试判定表

| 现象 | 首先检查 | 责任方向 |
|---|---|---|
| 所有模块都无法启动 | 时钟、复位、AXI-Lite 地址、XSA/驱动版本 | 集成 |
| 某模块 ABI 不匹配 | IP manifest 与 ELF 使用的驱动 | 交付/集成 |
| 从某层开始全部错误 | 该层权重地址、layer stride、KV 地址 | Weight/Memory |
| QKV 输出即错误 | x CRC、QKV 权重 layout、bias 顺序 | QKV 负责人 |
| QKV 正确、RoPE 错误 | position_base、cos/sin 地址、head-major stride | RoPE 负责人 |
| Prefill 正确、Decode 错误 | valid_rows=1、cache_len、start_pos | Scheduler/KV/Attention |
| 只在 64/65 边界错误 | block 切分、KV tile 边界、绝对位置 | Scheduler/KV/Attention |
| Attention 短序列正确、长序列漂移 | online-softmax 重缩放和数值范围 | Attention 负责人 |
| SwiGLU 输出错误 | BF16 格式、权重 pack、SiLU 近似、tile 累加 | SwiGLU 负责人 |
| token 错但 Final RMS 正确 | LM Head 权重、penalty、argmax tie-break | LM Head 负责人 |
| 结果正确但很慢 | perf_cycles、cache 字节、AXI burst/stall、日志 | 汇总人先分类 |
| HLS 快、全系统实现失败 | BRAM/CLB/拥塞/跨 SLR 路径 | 模块负责人和 Vivado 集成 |

## 10. 对目标工程后续需要调整的文件范围

本次不修改，下列是统一集成时的修改清单。

### PS 侧

- `fpga_protocol.h`、`fpga_tcp_server.c`：M00 协议、build info 和性能返回；
- `fpga_inference_scheduler.c/.h`：M01 block Prefill/Decode 调度和失败停止；
- `fpga_runtime.c/.h`：V2 全链路、统一 buffer 所有权、删除 token-wise RoPE 和 shadow/transpose 快路径；
- `ip_registry.c/.h`：M02 全部 V2 IP、ABI、IRQ 和超时；
- `fpga_buffers.c/.h`：M03 描述符、range cache 和 owner 状态；
- `fpga_model_memory_map.c/.h`：V2 中间 buffer 与权重地址；
- `sd_weight_store.c/.h`：M04 manifest、哈希、layout 和 immutable；
- `op_embedding.*` 到 `op_lm_head.*`：全部替换为 V2 逻辑接口和统一错误处理；
- `op_gqa_repeat.*`、`op_attention_value.*`、旧 `op_mlp.*`/`op_silu.*`：从生产构建清单移除，但可留在 reference/test 目录；
- 构建配置：新增 `-O2` Release，Debug 保留；生产关闭 TRACE 和 snapshot。

### HLS 侧

- M05 Embedding：BF16、128-bit 行读取；
- M06 RMSNorm：动态 `valid_rows`；
- M07 QKV：合并 Q/K/V、packed weight、head-major 输出；
- M08 RoPE：block 调用和绝对位置；
- M09 KV Update：有效范围直写 PL DDR；
- M10 Attention：GQA tiled online-softmax；
- M11 AttnOut：packed weight、8-lane；
- M12 Residual：动态行数和统一 BF16；
- M13 SwiGLU：动态行数、全 BF16 外部接口、中间维 tile；
- M14 LM Head：共享 row-major 权重、hidden 维 128-bit、PL argmax。

### Vivado/Vitis 侧

- 一次性导入整批 V2 IP；
- 一次性更新完整 Block Design；
- 重新实现并导出绑定 XSA；
- Vitis 基于新 XSA 重新生成驱动/BSP；
- 生成唯一匹配的 Release ELF；
- 禁止旧 XSA、新 bit、新 ELF 混用。

### 权重导出侧

- 输出完整 V2 权重目录；
- QKV/AttnOut/SwiGLU 按本文件 packed layout；
- Embedding/LM Head 共享 `[V,H]` BF16 row-major；
- 生成 manifest 和每个文件 SHA256；
- V1、V2 目录并存，验证前不覆盖旧权重。

## 11. 里程碑和职责

| 里程碑 | 完成标志 | 责任人 |
|---|---|---|
| A：架构冻结 | 本文件接口、layout、错误码评审通过 | 架构负责人+全体模块负责人 |
| B：模块完成 | 全部模块达到第 7 章交付门槛 | 各模块负责人 |
| C：RC1 冻结 | 所有 IP/驱动/权重/测试哈希锁定 | 汇总人 |
| D：一次性完整集成 | 完整 V2 BD、bit、XSA、ELF 生成 | 汇总人 |
| E：功能通过 | 第 8 章 A～D 全部用例通过 | 汇总人+验证人员 |
| F：性能通过 | 性能门槛和资源时序门槛通过 | 汇总人分类、对应负责人整改 |
| G：发布 | 全套文件绑定发布、回归和压力测试通过 | 汇总人/项目负责人 |

## 12. 最终执行原则

1. 先冻结全系统合同，所有人按同一合同实现；
2. 覆盖完整链路，不只优化当前耗时最大的几个模块；
3. 所有模块先在各自环境达到交付标准；
4. 汇总人只接收完整、可复现、有 golden 的模块包；
5. 所有模块作为一个 RC 批次一次性进入完整工程；
6. 调试依靠阶段 CRC、受控 snapshot 和性能计数，不依靠逐个加入或删除模块；
7. 任何修订形成新的完整 RC，再做全量回归；
8. 功能正确后才做性能判断，资源释放后才扩大并行度，数据流稳定后才考虑量化。

按照这套方式，模块开发可以并行，接口不会在集成现场反复变化；汇总人面对的是一套有统一输入输出和统一调试能力的完整系统，而不是十几个各自定义、逐个试装的 IP。
