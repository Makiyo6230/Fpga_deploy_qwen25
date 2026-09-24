# FPGA PS 中心化推理调度设计与实现指导

---

## 1. 文档目标

当前工程的调用方式是：Orin 负责完整的 Qwen2.5 推理流程，遇到某个支持的算子时，通过 TCP 将输入、权重和参数发送到 FPGA；PS 执行一个 PL IP 后，再把输出返回给 Orin。

这种方式适合验证单个 IP 的功能，但不适合完整推理，原因是：

1. 每个算子都需要经过一次 Orin—FPGA 通信。
2. 权重可能被重复序列化、上传和复制。
3. 中间激活值在 Orin、PS DDR、PL 之间反复搬运。
4. Orin 保留了 layer loop、KV Cache 和 Decode 状态，PS/PL 不能独立运行。
5. TCP 请求是同步单算子模型，无法自然地支持 Prefill、Decode、连续批处理和请求生命周期管理。

本文给出目标架构和实施顺序：

> SD 卡加载模型一次，权重常驻 PS DDR；PS/A53 负责整个推理图的调度；PL IP 只负责计算；Orin 只负责提交请求和接收生成 token。

本文是设计和实现指导，不直接修改 C、Python、Vivado 或 Vitis 文件。

---

## 2. 总体结论

推荐将 FPGA 软件系统改造成一个 **board-resident inference runtime**：

```text
                           ┌─────────────────────────┐
                           │          Orin           │
                           │ tokenizer / client      │
                           │ prompt token IDs        │
                           │ receive generated IDs   │
                           └────────────┬────────────┘
                                        │ high-level TCP protocol
                                        ▼
┌─────────────────────────────────────────────────────────────────┐
│                         FPGA PS / A53                            │
│  model loader │ request table │ scheduler │ KV allocator        │
│  layer loop   │ prefill/decode│ sampler   │ TCP server           │
└───────────────┬─────────────────────────────────────────────────┘
                │ AXI-Lite control + DDR physical addresses
                ▼
┌─────────────────────────────────────────────────────────────────┐
│                         FPGA PL                                  │
│ RMSNorm │ QKV │ RoPE │ KV │ Attention │ OutProj │ Add │ SwiGLU  │
└───────────────┬─────────────────────────────────────────────────┘
                │ AXI HP/HPC / SmartConnect
                ▼
         PS DDR activation / weights / workspace / KV

SD/eMMC ──(boot or model load only)──> PS DDR weight arena
```

这里的“PS 控制”不是让 A53 执行矩阵乘法，而是让 A53：

- 决定当前执行哪个 request、哪个阶段和哪一层；
- 为每个 PL IP 准备输入、输出、权重和 KV 的 DDR 地址；
- 配置 shape、layer ID、seq_len 等寄存器并启动 IP；
- 等待中断或 `ap_done`，更新状态后提交下一个 IP；
- 管理权重、激活缓冲、KV Cache 和生成 token 的生命周期。

只要各个 IP 的 `m_axi` 都连接到正确的 DDR 通路，上一个 IP 的输出就可以直接作为下一个 IP 的输入，PS 不需要把中间张量送回 Orin。

---

## 3. 当前工程基线

### 3.1 当前 Orin 仍然拥有完整推理循环

当前 [qwen2_generate_fpga.py](../orin_runtime/qwen2_generate_fpga.py) 在 Orin 上执行：

```text
tokenizer
embedding
for layer in 0 .. 23:
    input RMSNorm
    QKV projection
    RoPE
    KV update / GQA
    attention
    attention output projection
    residual add
    post-attention RMSNorm
    SwiGLU MLP
    residual add
final RMSNorm
LM Head
greedy decode
```

FPGA 只作为各个算子的远程 backend。Orin 侧的 `StaticKVCache` 也仍然保存主要 KV 状态，因此当前结构不是板端完整推理。

### 3.2 PS 端目前主要是单算子分发器

[fpga_runtime.c](../ps_runtime/src/fpga_runtime.c) 的 `fpga_runtime_dispatch()` 当前分发 RMSNorm、QKV、RoPE、KV、Attention、Add、SwiGLU、LM Head 等单个操作。

协议头中虽然已经定义了：

```c
FPGA_OP_RUN_QWEN_LAYER       = 100
FPGA_OP_RUN_PREFILL_BLOCK    = 101
FPGA_OP_RUN_DECODE_ONE_TOKEN = 102
```

但这些高层 opcode 尚未在 `fpga_runtime_dispatch()` 中实现，最终会进入 `default` 并返回 `FPGA_STATUS_UNSUPPORTED`。Orin 侧已经存在 `run_layer()` 雏形，但它并不能让 PS 自动执行整个 layer。

### 3.3 当前缓冲区和权重管理不适合常驻模型

[fpga_buffers.c](../ps_runtime/src/fpga_buffers.c) 当前使用静态数组：

```text
activation_a  16 MB
activation_b  16 MB
workspace     32 MB
weights       64 MB
output        16 MB
```

这套结构适合单算子测试，不适合放置完整模型。LM Head 还在 [op_lm_head.c](../ps_runtime/src/op_lm_head.c) 中单独维护约 272 MB 的 tied embedding/LM Head 权重。

Qwen2.5-0.5B 的完整 BF16 权重约 942 MiB，建议给模型权重预留约 1.25 GiB 的 PS DDR region，并将各层权重变成地址描述符，而不是每次从 TCP payload 上传。

### 3.4 当前硬件约束必须纳入调度

当前工程和阶段文档中存在以下约束：

- 多个 IP 的 `rows` 上限约为 36，Prefill 需要分块。
- 当前 QK/Attention 路径存在约 64 的 `key_len` 限制，不能直接视为完整 2048 上下文实现。
- KV 配置可以描述 `max_seq=2048`，但 KV 存储长度和 Attention 实际读取能力是两个问题。
- SwiGLU、Residual Add、QKV 等路径存在 FP16、BF16、FP32 数据格式边界，需要在板端 pipeline 中统一。
- 当前文档仍记录了生成 token 未完成数值签收、PL DDR 地址重叠告警以及部分 Attention 时序问题。

因此第一阶段目标应是“小 prompt、短上下文、batch=1 的板端闭环”，而不是一开始承诺完整生产级模型能力。

---

## 4. mini-SGLang 对 FPGA 的可迁移抽象

参考项目为官方 [mini-SGLang](https://github.com/sgl-project/mini-sglang)。它的重点不是某个特定 CUDA kernel，而是把推理拆成请求调度、Prefill/Decode、KV 管理和 Engine 执行几个相对独立的组件。

可重点参考：

- [scheduler.py](https://raw.githubusercontent.com/sgl-project/mini-sglang/main/python/minisgl/scheduler/scheduler.py)：主调度循环、批次准备、执行和结果处理。
- [prefill.py](https://raw.githubusercontent.com/sgl-project/mini-sglang/main/python/minisgl/scheduler/prefill.py)：Prefill token budget、分块和等待队列。
- [decode.py](https://raw.githubusercontent.com/sgl-project/mini-sglang/main/python/minisgl/scheduler/decode.py)：运行中的请求和 Decode 批次。
- [cache.py](https://raw.githubusercontent.com/sgl-project/mini-sglang/main/python/minisgl/scheduler/cache.py)：KV 页面分配、释放和前缀缓存基础。
- [engine.py](https://raw.githubusercontent.com/sgl-project/mini-sglang/main/python/minisgl/engine/engine.py)：权重一次加载、KV pool 和 forward 执行。

对应关系如下：

| mini-SGLang 组件 | FPGA PS 对应实现 | 第一阶段是否必须 |
|---|---|---|
| Scheduler | A53 主循环、请求状态机 | 是 |
| PrefillManager | 等待队列、prompt 分块、token budget | 是 |
| DecodeManager | 运行请求集合、每轮一个 token | 是 |
| TableManager | request 表、token 表、seq_len | 是 |
| CacheManager | KV slot/page allocator | 先做连续区，后做分页 |
| Engine | PL IP descriptor 提交器 | 是 |
| Radix/prefix cache | 前缀树和复用的 KV 页面 | 后续 |
| CUDA stream overlap | 双缓冲、IP 中断、descriptor ring | 后续 |

### 4.1 不应直接照搬的部分

mini-SGLang 面向 GPU，Engine 可以把权重和 KV pool 直接放在 CUDA memory，并使用 CUDA stream、CUDA graph 和 GPU kernel。FPGA 上对应的是：

- 权重放在 PS DDR，由 PL 通过 HP/HPC 端口读取；
- KV 可以先放 PS DDR，确认 PL DDR 地址和带宽后再迁移；
- 用 AXI-Lite、AXI DMA/SmartConnect、`ap_start/ap_done` 或中断替代 CUDA launch；
- 用固定 shape 的 descriptor 和 ping-pong buffer 替代 CUDA graph；
- 先实现同步正确性，再实现 overlap。

### 4.2 推荐的迁移顺序

不要第一步就实现完整 Radix Cache。推荐顺序是：

```text
常驻权重
  → PS layer loop
  → batch=1 Decode
  → 分块 Prefill
  → 长上下文 Attention
  → 多 request
  → paged KV
  → prefix/Radix cache
  → overlap 和融合
```

如果 Attention IP 不能读取非连续 KV 页面，那么即使 PS 有 page table，也不能直接获得真正的 paged attention；此时只能用连续 KV slot，或者由 PS/PL 先将页面 gather 到连续 workspace。

---

## 5. PS DDR、SD 卡和 PL DDR 设计

### 5.1 板级资源

根据本地手册 `C:\Users\makiyo\Desktop\每日思考\AXU9EGB开发板用户手册`：

- PS 侧 DDR4：4 GB，64-bit，Bank504。
- PL 侧 DDR4：2 GB，32-bit，Banks64/65。
- MicroSD：连接 PS Bank501 的 SDIO，可存放启动文件、文件系统和用户数据。

因此，SD 卡适合作为模型持久化存储，PS DDR 适合作为运行时权重和激活内存。QSPI 不适合存放约 1 GB 的完整模型。

### 5.2 推荐内存分工

| 区域 | 推荐内容 | 生命周期 |
|---|---|---|
| SD/eMMC | 权重文件、manifest、版本信息 | 掉电保存 |
| PS DDR weight arena | 所有常驻权重 | 模型加载后只读 |
| PS DDR activation A/B | 层间输入输出 | 单个 job 或 batch |
| PS DDR workspace | QKV、Attention、MLP 临时结果 | 单个 layer 或 batch |
| PS DDR request/KV metadata | request 状态、页面映射 | 运行期间 |
| PS DDR KV | V0 的连续 KV Cache | request 生命周期 |
| PL DDR KV | V1 之后的大规模 KV Cache | request/模型生命周期 |
| BRAM | FIFO、tile、局部累加器、LUT | IP 内部 |

V0 建议把 KV Cache 也放在 PS DDR，先避开当前 PL DDR 地址重叠告警。确认 MIG、XSA、SmartConnect、地址范围和测试结果后，再迁移到 PL DDR。

### 5.3 逻辑内存布局

不要在文档或 C 代码中直接假设固定绝对地址，先通过 linker script 和生成的 `xparameters.h` 确定实际范围。逻辑布局可以是：

```text
PS DDR
├── runtime / stack / heap
├── TCP command and event buffers
├── weight_arena              ≈ 1.25 GiB
├── activation_a              现有 16 MB 可作为起点
├── activation_b              现有 16 MB 可作为起点
├── attention_workspace       需要按 tile 和 batch 调整
├── mlp_workspace             需要按 IP 约束调整
├── request_table
├── KV metadata / page table
├── KV cache                  V0 可放这里
└── debug / telemetry
```

模型区建议按 64B 或更高粒度对齐。权重、激活和输出的 cache policy 必须明确，不能只依赖 C 指针类型。

### 5.4 KV Cache 容量估算

当前 Qwen2.5 配置为 2 个 KV heads、head dimension 64、BF16。每个 token、每层的 K/V 字节数约为：

```text
2（K 和 V）× 2（KV heads）× 64（head_dim）× 2（BF16 bytes）
= 512 bytes / token / layer
```

24 层约为：

```text
512 × 24 = 12,288 bytes / token
```

单请求 2048 token 约为 24 MiB，不是 PS DDR 的主要容量压力；真正的难点是 Attention 如何高效、正确地读取 KV，以及多 request 时如何分配和回收。

---

## 6. SD 到 PS DDR 的模型加载方案

### 6.1 不建议运行时解析原始 safetensors

当前 Orin 使用 `model.safetensors`。在裸机 PS 上直接实现完整 safetensors 解析会引入：

- JSON header 解析；
- 多文件 shard 管理；
- dtype、shape、stride 和 layout 处理；
- 大文件偏移和错误恢复；
- 模型权重格式与 HLS IP 格式之间的转换。

推荐在 PC 上离线转换：

```text
model.safetensors
        │ offline converter
        ▼
model.bin 或 weight_000.bin、weight_001.bin ...
model_manifest.bin/json
```

离线转换器负责：

1. 提取 Qwen2.5 的每层权重。
2. 转换为 IP 实际需要的 BF16/FP16/FP32 格式。
3. 转换为 HLS 读取效率更高的 layout。
4. 按 64B 或 IP 要求对齐。
5. 生成 offset、长度、shape、dtype 和 checksum。

### 6.2 manifest 最小格式

建议包含以下信息：

```text
magic
format_version
model_id
model_config_hash
hidden_size
intermediate_size
num_layers
num_heads
num_kv_heads
head_dim
vocab_size
tensor_count

tensor[n]:
    name
    layer_id
    file_id
    file_offset
    ddr_offset
    byte_length
    rows
    cols
    dtype
    layout
    checksum
```

PS 加载后不应在每次运行时重新解析这些信息，而是将它们整理成内存中的 `fpga_model_context`。

### 6.3 PS 端加载流程

当前 runtime 是裸机 C/lwIP，最短路径是给 Vitis BSP 加入 `xilffs/FatFs`：

```text
fpga_runtime_init()
    ├── init SD controller
    ├── mount FAT filesystem
    ├── read manifest
    ├── validate model config/version
    ├── reserve model arena
    ├── read weight file by chunks
    ├── flush weight DDR range
    ├── verify checksum
    └── model_context.ready = true
```

建议使用 1–4 MiB 的文件读取 chunk，具体值通过 SD 实测确定。SD 只参与启动或切换模型，不应该参与每个 token 的运行路径。

### 6.4 裸机和 Linux 的差异

裸机：

- linker script 预留连续 DDR 区域；
- FatFs 读取 SD；
- C 指针通常可直接作为 PL 可访问地址使用，但仍要确认地址映射和 cache 操作；
- 适合当前 lwIP server。

Linux/PetaLinux：

- 文件读取可以使用 `open/pread`；
- 但普通虚拟地址不能直接写入 HLS `m_axi` 地址寄存器；
- 需要 reserved-memory、CMA、DMA 映射、UIO/VFIO 或专用驱动；
- 必须处理 `dma_sync` 和 cache coherency。

当前工程建议先使用“裸机 + FatFs + linker 预留区”，不要在同一阶段同时切换到 Linux 驱动模型。

---

## 7. 模型上下文和权重描述符

### 7.1 运行时对象

建议在 PS runtime 中增加以下逻辑对象：

```c
typedef struct {
    uint64_t ddr_addr;
    uint32_t bytes;
    uint32_t rows;
    uint32_t cols;
    uint32_t dtype;
    uint32_t layout;
} fpga_tensor_ref_t;

typedef struct {
    fpga_tensor_ref_t input_norm;
    fpga_tensor_ref_t q_weight;
    fpga_tensor_ref_t k_weight;
    fpga_tensor_ref_t v_weight;
    fpga_tensor_ref_t q_bias;
    fpga_tensor_ref_t k_bias;
    fpga_tensor_ref_t v_bias;
    fpga_tensor_ref_t o_weight;
    fpga_tensor_ref_t o_bias;
    fpga_tensor_ref_t post_norm;
    fpga_tensor_ref_t gate_weight;
    fpga_tensor_ref_t up_weight;
    fpga_tensor_ref_t down_weight;
} fpga_layer_weights_t;

typedef struct {
    bool ready;
    uint64_t model_id;
    uint64_t weight_base;
    uint32_t weight_bytes;
    fpga_tensor_ref_t embedding;
    fpga_tensor_ref_t lm_head;
    fpga_tensor_ref_t final_norm;
    fpga_layer_weights_t layers[24];
} fpga_model_context_t;
```

实际结构应以工程的数据类型、ABI 和 32/64 位平台为准。重点是：算子运行时只拿 `fpga_tensor_ref_t`，不再拿 TCP payload 中的完整权重。

### 7.2 权重缓存策略

模型加载后：

- 权重被视为只读；
- 只在加载完成时 flush 一次，或按平台 DMA 规则同步；
- 每次运行只设置 weight DDR address；
- 不再重复上传、复制和校验完整权重；
- 可将 `op_lm_head.c` 的静态权重存储迁移到统一 model arena；
- embedding 和 tied LM Head 共享同一份物理权重。

当前每个 `op_*` wrapper 都有自己的 flush/invalidate 逻辑，需要区分：

```text
read-only weight：加载后同步，运行时不重复 flush
PS 写、PL 读 input：启动前 flush
PL 写、PS 读 output：完成后 invalidate
PL 写、PL 读 intermediate：只需保证 AXI 写读顺序
```

最终 cache 策略要结合是否使用 ACP/HPC coherent path、是否为裸机和 Vivado 连接方式确认。

---

## 8. PS 调度器设计

### 8.1 请求状态

第一版每个请求至少包含：

```c
typedef enum {
    FPGA_REQ_FREE = 0,
    FPGA_REQ_WAITING,
    FPGA_REQ_PREFILL,
    FPGA_REQ_RUNNING,
    FPGA_REQ_FINISHED,
    FPGA_REQ_ABORTED,
    FPGA_REQ_ERROR
} fpga_request_state_t;

typedef struct {
    uint32_t request_id;
    fpga_request_state_t state;
    uint32_t *token_ids;
    uint32_t prompt_len;
    uint32_t seq_len;
    uint32_t max_new_tokens;
    uint32_t generated_tokens;
    uint32_t next_token;
    uint64_t kv_base;
    uint32_t kv_capacity_tokens;
    uint32_t layer_id;
    uint32_t phase;
    uint32_t finish_reason;
} fpga_request_context_t;
```

V0 只需要一个 request slot，也可以保留数组形式，为后续多请求做接口准备。

### 8.2 状态机

```text
BOOT
  │
  ├── LOAD_MODEL_FROM_SD
  │       └── READY
  │
  └── WAIT_REQUEST
          ├── OPEN_REQUEST
          │     └── allocate token buffer / KV slot
          ├── PREFILL
          │     └── prompt chunk → all 24 layers
          ├── DECODE
          │     └── one token → all 24 layers
          ├── STREAM_TOKEN
          ├── FINISHED
          └── ABORTED / ERROR
```

### 8.3 Prefill 调度

Prefill 输入是一段 prompt token。由于当前 IP 的 `rows` 约束，不能一次把任意长度 prompt 送入所有算子。

推荐：

```text
prefill_chunk = min(remaining_prompt_tokens, hardware_rows_limit)
```

第一版将 `hardware_rows_limit` 固定为 36 或通过 `QUERY_CAPS` 返回。每个 chunk：

1. Embedding 得到 activation。
2. 对 layer 0 到 layer 23 依次执行完整 layer。
3. 将 K/V 写入该 request 的连续 KV 区。
4. 更新 `seq_len`。
5. 还有 prompt 时继续下一个 chunk。
6. 最后一个 chunk 完成后执行 final RMSNorm 和 LM Head，得到第一个生成 token。

Prefill 的调度预算应同时受以下因素限制：

- IP 支持的最大 rows；
- activation/workspace 可用容量；
- 当前 KV 容量；
- 单次任务的最大允许时间；
- 是否需要保留 Decode 请求的服务能力。

### 8.4 Decode 调度

Decode 每轮为每个运行中的 request 生成一个 token：

```text
while running_requests not empty:
    select decode batch
    for each request in batch:
        input = request.next_token
    execute all layers
    final RMSNorm + LM Head
    obtain selected_token
    update request.seq_len and request.next_token
    emit token event
    finish on EOS or max_new_tokens
```

V0 只做 batch=1。V2 再将多个 request 合并成 Decode batch，并解决每个 request 的 KV 地址不同、序列长度不同和输出 token 不同的问题。

### 8.5 调度策略

初期推荐：

```text
有等待中的 Prefill：按 token budget 处理一小块
没有等待中的 Prefill：运行 Decode
等待时间过长：限制连续 Prefill，避免 Decode 饥饿
```

这对应 mini-SGLang 的 Prefill/Decode 分离思想。不同场景可以配置：

- latency 优先：Decode 优先；
- 吞吐优先：Prefill token budget 更大；
- 混合服务：Prefill 每轮最多占用固定 token 数，并为 Decode 保留时隙。

---

## 9. PS 控制的完整 Qwen layer

### 9.1 单层数据流

每层可以抽象成：

```text
input_hidden = activation_a

RMSNorm(input_hidden, input_norm_weight)
    → activation_b

QKV(activation_b, q/k/v weights and bias)
    → q_buffer, k_buffer, v_buffer

RoPE(q_buffer, k_buffer, position)
    → q_buffer, k_buffer

KV_UPDATE(layer_id, seq_pos, k_buffer, v_buffer)

ATTENTION(q_buffer, kv_base/page_table, seq_len)
    → attention_buffer

OUT_PROJ(attention_buffer, o_weight, o_bias)
    → activation_b

ADD(input_hidden, activation_b)
    → activation_a

RMSNorm(activation_a, post_norm_weight)
    → activation_b

SWIGLU(activation_b, gate/up/down weights)
    → mlp_buffer

ADD(activation_a, mlp_buffer)
    → activation_a
```

下一层继续使用 `activation_a`。如果某个 IP 的输出格式不同，必须显式指定转换 buffer，不能默认不同 IP 可以直接读取。

### 9.2 PS layer loop 伪代码

```c
static fpga_status_t run_qwen_layer(
    fpga_runtime_t *runtime,
    fpga_request_context_t *request,
    uint32_t layer_id,
    uint32_t rows)
{
    const fpga_layer_weights_t *w =
        &runtime->model.layers[layer_id];

    run_rmsnorm(runtime, runtime->activation_a,
                runtime->activation_b, w->input_norm, rows);

    run_qkv(runtime, runtime->activation_b,
            runtime->q_buffer, runtime->k_buffer,
            runtime->v_buffer, *w, rows);

    run_rope(runtime, runtime->q_buffer,
             runtime->k_buffer, request->seq_len, rows);

    run_kv_update(runtime, request, layer_id,
                  runtime->k_buffer, runtime->v_buffer, rows);

    run_attention(runtime, request, layer_id,
                  runtime->q_buffer, runtime->attention_buffer,
                  rows);

    run_attention_out_proj(runtime, runtime->attention_buffer,
                           runtime->activation_b, w->o_weight,
                           rows);

    run_add(runtime, runtime->activation_a,
            runtime->activation_b, runtime->activation_a, rows);

    run_rmsnorm(runtime, runtime->activation_a,
                runtime->activation_b, w->post_norm, rows);

    run_swiglu(runtime, runtime->activation_b,
               runtime->mlp_buffer, *w, rows);

    run_add(runtime, runtime->activation_a,
            runtime->mlp_buffer, runtime->activation_a, rows);

    return FPGA_STATUS_OK;
}
```

这段是结构伪代码，不应直接复制到当前工程。当前 wrapper 的参数、output layout、寄存器和数据类型仍需按各个 IP 的实际接口适配。

### 9.3 一个 token 的完整流程

```text
input token ID
    ↓
Embedding
    ↓
for layer = 0 .. 23:
    run_qwen_layer()
    ↓
Final RMSNorm
    ↓
LM Head（使用常驻 tied weight）
    ↓
selected_token / selected_score
    ↓
更新 request.next_token、seq_len、KV 状态
```

如果使用当前 LM Head 的 `selected_token` 功能，PS 可以直接做 greedy decode，不需要把完整 vocab logits 传回 Orin。若要支持 top-k、top-p，需要在 PS 上增加 sampler，或者增加 PL sampling IP。

---

## 10. KV Cache 设计路线

### 10.1 V0：连续 KV slot

V0 不实现分页 KV。为每个 request 预留连续空间：

```text
kv_base(request_id, layer_id)
    = request_base
    + layer_id * layer_stride
```

优点：

- 与当前 `layer_id/start_pos/token_count/max_seq` 形式更接近；
- 不需要立即修改 Attention IP；
- 容易在 PS DDR 上验证；
- 方便对照 Orin 的 dense KV Cache。

缺点：

- request 结束后可能产生碎片；
- 无法直接支持真正的 page table；
- 不能直接实现 Radix prefix reuse。

### 10.2 V1：固定 slot allocator

给每个 request 分配固定最大上下文 slot：

```text
KV_POOL
├── request 0 slot
├── request 1 slot
├── request 2 slot
└── ...
```

PS 保存空闲 slot 链表，request 结束后归还。这个版本可以支持多个 request，但容量利用率低。

### 10.3 V2：paged KV

将 KV 按 token page 划分，例如每页 16、32 或 64 token，由实测带宽和 IP 接口决定：

```text
logical position → page_id → physical KV page
```

PS 维护：

- free page list；
- request 的 page table；
- page 的 token 使用范围；
- 结束 request 后的批量回收；
- 可选的 prefix cache 引用计数。

但要注意：当前 Attention IP 如果只接受连续 K/V 地址，page table 仅存在于 PS 软件中还不够。必须修改 Attention 接口，使其能够：

1. 直接读取 page table；或
2. 接收 page descriptor list；或
3. 由 PL/PS 先将页面 gather 到连续 workspace。

### 10.4 Radix/prefix cache

Radix Cache 应放在 paged KV 正确之后。需要额外实现：

- token prefix 的树节点；
- page 引用计数；
- 命中后复用已有 KV；
- 淘汰策略；
- request 结束后的尾页处理。

它是吞吐优化，不是 PS 中心化推理的前置条件。

---

## 11. Orin—PS 高层协议

### 11.1 从算子协议升级为任务协议

当前 TCP 协议主要承载算子输入、权重和输出。建议保留现有单算子 opcode 用于回归测试，同时增加高层命令：

```text
QUERY_CAPS
LOAD_MODEL(model_id)
OPEN_REQUEST(request_id, token_ids, max_new_tokens, sampling)
RUN_PREFILL(request_id)
RUN_GENERATE(request_id)
POLL_JOB(job_id)
STREAM_TOKEN(request_id)
ABORT_REQUEST(request_id)
CLOSE_REQUEST(request_id)
```

### 11.2 推荐的请求生命周期

```text
Orin                         FPGA PS
  │                             │
  ├── QUERY_CAPS ──────────────>│
  │<──────── capabilities ──────┤
  │                             │
  ├── LOAD_MODEL(model_id) ────>│ SD → PS DDR
  │<──────── MODEL_READY ───────┤
  │                             │
  ├── OPEN_REQUEST(prompt IDs) >│ 保存 token，分配 KV
  │<──────── job_id ─────────────┤
  │                             │
  ├── RUN_GENERATE(job_id) ────>│ PS 内部完成所有 layer
  │<──── TOKEN_EVENT(token_id) ──┤
  │<──── TOKEN_EVENT(token_id) ──┤
  │<──── FINISH_EVENT ───────────┤
```

### 11.3 为什么要异步 job

当前 [fpga_tcp_server.c](../ps_runtime/src/fpga_tcp_server.c) 的 `process_request()` 是同步调用 `fpga_runtime_dispatch()`。完整 Prefill 或 Decode 可能持续较长时间，不建议在 TCP receive callback 中一直阻塞。

推荐：

1. TCP 收到高层命令后快速返回 `job_id`。
2. A53 scheduler 在主循环或独立任务中执行 job。
3. 生成 token 后放入 event queue。
4. Orin 通过 poll 或保持连接读取 token event。
5. 低层单算子调试命令仍可同步执行。

### 11.4 传输内容控制

高层协议不应返回：

- 完整激活值；
- 完整 Q/K/V；
- 完整 Attention matrix；
- 默认完整 vocab logits；
- 每层调试 tensor。

正常模式只返回：

```text
request_id
token_id
seq_len
selected_score（可选）
finish_reason
timing summary（可选）
```

完整 tensor 只在 debug flag 下返回，并且应限制最大长度。

---

## 12. 软件实现落点

以下是建议的最小改造范围。第一阶段不需要修改无关模块。

### 12.1 缓冲区和内存管理

文件：

- `ps_runtime/include/fpga_buffers.h`
- `ps_runtime/src/fpga_buffers.c`

修改目标：

- 将固定 `weights_storage[64 MB]` 改为 model arena 引用或显式分配器；
- 增加 activation ping-pong、workspace、KV metadata 的生命周期；
- 增加 64B 对齐和容量检查；
- 区分临时 buffer、模型只读 buffer 和 request buffer；
- 提供 `address + bytes`，不要只暴露普通 C 指针。

### 12.2 模型上下文和高层执行图

文件：

- `ps_runtime/include/fpga_runtime.h`
- `ps_runtime/src/fpga_runtime.c`

修改目标：

- 在 `fpga_runtime_t` 中加入 `model_context`、request table、scheduler state；
- 在 `fpga_runtime_init()` 后增加 SD/FatFs 和模型加载阶段；
- 增加 `run_qwen_layer()`；
- 增加 `run_prefill_block()`；
- 增加 `run_decode_one_token()`；
- 在 `fpga_runtime_dispatch()` 的 switch 中接入高层 opcode；
- 统一 `hw_time_us` 和各阶段 timing 统计。

### 12.3 LM Head 和 Embedding

文件：

- `ps_runtime/src/op_lm_head.c`
- `ps_runtime/src/op_embedding.c`
- 对应头文件

修改目标：

- 让 embedding 和 LM Head 共享 model arena 中的 tied weight；
- 保留现有的 selected token 路径；
- 将“上传权重”和“使用常驻权重”分为两个 API；
- 常驻权重不在每次 run 中重复拷贝；
- 校验 vocab size、hidden size、dtype 和权重字节数。

### 12.4 协议和 TCP server

文件：

- `ps_runtime/include/fpga_protocol.h`
- `ps_runtime/src/fpga_tcp_server.c`

修改目标：

- 增加 `LOAD_MODEL`、`OPEN_REQUEST`、`RUN_PREFILL`、`RUN_GENERATE`、`POLL` 等 payload；
- 增加 job 状态和 event queue；
- 高层命令只传控制信息和 token ID；
- 保留现有单算子协议作为 debug/regression；
- 避免在 lwIP callback 中阻塞完整生成任务。

### 12.5 Orin 客户端

文件：

- `orin_runtime/fpga_runtime_client.py`
- `orin_runtime/protocol.py`
- `orin_runtime/qwen2_generate_fpga.py`

修改目标：

- 增加 `load_model()`、`open_request()`、`run_prefill()`、`generate()`；
- 将 prompt token ID 一次性发送给 FPGA；
- 让 Orin 不再调用每个模块 backend 组成完整 layer；
- 保留现有 per-op backend，用于单元测试和数值对比；
- Orin 只对返回的 token ID 做 detokenize。

### 12.6 Vitis、BSP 和 Vivado

这些内容不在当前 Git 仓库的维护路径中，需要在本地 Vitis 工程中处理：

```text
D:\FPGA_PRO\llme_workspace
```

需要确认：

- linker script 的 PS DDR reserved region；
- `xilffs`/FatFs BSP；
- SD 控制器初始化；
- HLS IP 的 `m_axi` 是否连接到正确 HP/HPC 端口；
- SmartConnect 地址映射；
- PS DDR 与 PL DDR 的实际物理地址范围；
- `xparameters.h` 中的 IP base address；
- XSA 和 Vivado Address Editor 是否与 C fallback 地址一致。

仓库中的历史 Tcl、旧版 base address 和 `fpga_platform_config.h` 的 fallback 值不能替代当前 XSA 的实际配置。

---

## 13. 推荐实施阶段和验收标准

### V0：单请求板端 Decode 闭环

目标：batch=1、greedy、连续 KV、短上下文。

实施：

1. 离线生成 `model.bin + manifest`。
2. PS 从 SD 读取权重到 PS DDR。
3. 完成 model context 和 layer weight descriptor。
4. 将当前单算子 wrapper 串成 PS layer loop。
5. 实现 `RUN_DECODE_ONE_TOKEN`。
6. LM Head 只返回 selected token。
7. Orin 发送 token ID，不再发送每层输入和权重。

验收：

- 权重只上传/加载一次；
- 一个 Decode token 不产生模块级 TCP 往返；
- PS 能连续执行 layer 0–23；
- 生成 token 与 Orin/PyTorch golden 一致；
- 可以打印每个 layer 的输出摘要和耗时；
- 出错后 request 能进入 ERROR，而不是死循环。

### V1：分块 Prefill 和更长上下文

实施：

- 实现 `RUN_PREFILL_BLOCK`；
- 按 `rows <= 36` 分块；
- 将 KV 写入 PS DDR；
- 修正 Attention 的 `key_len` 限制；
- 增加异步 job 和 token event；
- 支持 prompt 多 chunk 连续执行。

验收：

- prompt 长度超过单次 rows 限制时仍能正确运行；
- `seq_len`、KV 写入位置和 RoPE position 正确；
- Prefill 后第一个 Decode token 与 golden 一致；
- Orin 不接收中间激活。

### V2：多请求和连续批处理

实施：

- waiting/running request 队列；
- Prefill token budget；
- Decode batch；
- 固定 KV slot allocator；
- request 取消、超时和资源回收；
- 每个请求独立的 output event。

验收：

- 一个请求 Prefill 时，其他请求不会永久饥饿；
- KV slot 不发生越界或交叉覆盖；
- request 结束后资源可以复用；
- 单请求结果与 batch=1 结果一致。

### V3：paged KV、overlap 和性能优化

实施：

- page allocator 和 page table；
- Attention 直接消费 page descriptor；
- PL interrupt；
- descriptor ring；
- activation 双缓冲；
- RoPE+KV、OutProj+Add、MLP 等融合；
- burst、tile、带宽和数据格式优化。

验收：

- 多 request 能共享 KV pool；
- page 回收和 prefix reuse 正确；
- 调度、PL 计算和结果处理可以部分重叠；
- 性能数据能区分 SD、PS、AXI、PL 和 TCP 开销。

---

## 14. 调试和验证方法

### 14.1 Golden 分层校验

不要只比较最后一个 token。建议按以下顺序比较：

```text
Embedding output
layer 0 RMSNorm
layer 0 QKV
layer 0 RoPE
layer 0 KV write
layer 0 Attention
layer 0 MLP
layer 0 output
layer 1 output
...
final RMSNorm
LM Head selected token
```

每个阶段可以只导出少量采样值、最大绝对误差、均方误差和 checksum，不要默认通过 TCP 返回完整大张量。

### 14.2 内存和地址验证

上板前必须生成并保存一份实际内存表：

```text
region name
physical start
physical end
size
owner
cache policy
PL access path
```

重点检查：

- weight arena 是否与 runtime/BSS/heap 重叠；
- PS DDR 和 PL DDR 地址是否混淆；
- 每个 HLS `m_axi` 端口是否连接到预期 DDR；
- 64-bit 地址寄存器是否正确写入高低 32 位；
- flush/invalidate 范围是否覆盖完整 tensor；
- 多个 IP 是否同时访问同一输出 buffer。

### 14.3 通信量验证

V0 应记录：

```text
model load bytes：启动阶段一次
prompt bytes：一次
per-token command bytes：小
per-token response bytes：token event
intermediate tensor bytes over TCP：必须为 0
per-op weight upload bytes：必须为 0
```

如果仍然看到 QKV、MLP 或 LM Head 的几十 MB payload，说明 Orin 仍在走旧的单算子路径。

---

## 15. 性能优化顺序

建议按以下顺序优化，不要一开始就做复杂调度：

1. 去掉每个算子的 TCP 往返。
2. 去掉每次调用的权重上传和大块 memcpy。
3. 确认 PL 直接读取 PS DDR 的 burst 效率。
4. 将激活 buffer 做 ping-pong，减少不必要的复制。
5. 用中断代替长时间 `ap_done` polling。
6. 对 Prefill 和 Decode 分别优化 shape。
7. 融合访存相邻的算子。
8. 最后再实现连续批处理、paged KV 和 prefix cache。

最重要的指标不是单个 IP 的理论耗时，而是：

```text
端到端 token latency
= PS 调度开销
+ AXI/DDR 访存开销
+ PL 计算开销
+ 必要的数据格式转换
+ TCP token event 开销
```

---

## 16. 主要风险和处理建议

| 风险 | 影响 | 处理建议 |
|---|---|---|
| PS DDR/PL DDR 地址重叠 | 数据覆盖、PL 读错 | 以当前 XSA、Address Editor、`xparameters.h` 为准 |
| 普通虚拟地址写入 HLS | Linux 下 PL 访问非法 | 使用 reserved-memory/CMA/DMA 映射 |
| Attention 只支持短 key_len | 无法支持 2048 上下文 | 改成 tiled/streaming Attention |
| HLS rows 上限 36 | 长 prompt 无法一次处理 | Prefill 分块，并维护 position/seq_len |
| FP16/BF16/FP32 混用 | 残差数值错误 | manifest 标注 dtype，增加明确转换边界 |
| 权重 layout 不一致 | 输出完全错误 | 离线 converter 与 HLS 读取顺序统一 |
| LM Head 权重重复存储 | 占用大量 DDR | embedding/LM Head 使用同一物理权重 |
| TCP callback 长时间阻塞 | 连接异常、无法处理新命令 | job queue + poll/stream |
| 先做 Radix Cache | 调试面过大 | 先做连续 KV 和 batch=1 |
| 当前生成结果未数值签收 | 端到端结果不可信 | 先做分层 golden 对比 |

---

## 17. 第一版建议的最小接口

如果现在开始实现，建议先只增加以下 5 个高层能力：

```text
QUERY_CAPS
LOAD_MODEL
OPEN_REQUEST
RUN_GENERATE
POLL_TOKEN
```

其中 `RUN_GENERATE` 内部可以暂时同步执行，但软件接口要预留 `job_id`，后续再改成异步，不要让协议绑定到单算子 payload。

第一版参数范围建议固定为：

```text
batch              = 1
sampling           = greedy
prefill_chunk      <= 36 tokens
attention key_len  <= 当前已验证上限
KV                 = PS DDR 连续 slot
output             = selected_token
debug              = 默认关闭
```

完成这个闭环后，再逐步放开上下文长度、batch、sampling 和 KV 组织形式。

---

## 18. 最终建议

这项工作应被拆成两个层次：

### 必须先实现的运行时能力

1. SD→PS DDR 的一次性模型加载。
2. 统一 model context 和 layer weight descriptor。
3. PS 控制 24 层 layer loop。
4. PS 内部 activation/weight/KV 地址传递。
5. `RUN_PREFILL_BLOCK` 和 `RUN_DECODE_ONE_TOKEN`。
6. Orin—PS 的高层任务协议。
7. token 级结果返回。

### 后续性能能力

1. paged KV。
2. Radix/prefix cache。
3. continuous batching。
4. interrupt、descriptor ring 和 overlap。
5. 算子融合、burst 和量化。

最小可行路径不是复刻完整 SGLang，而是先实现它的四个核心思想：

```text
板端 Scheduler
Prefill / Decode 分离
常驻权重
KV Cache 生命周期管理
```

当前仓库已经具备部分算子 wrapper、DDR/AXI 访问路径和高层 opcode 雏形，因此最合理的下一步是优先改造 `ps_runtime`，而不是继续扩大 Orin 侧的单算子 backend。

