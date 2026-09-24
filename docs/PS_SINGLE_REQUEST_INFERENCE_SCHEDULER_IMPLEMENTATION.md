# AXU9EGB 上 PS 单请求完整推理调度实施手册

> 工程：Fpga_deploy_qwen25  
> 实施对象：llm_sd_workspace/llm_app 与 orin_runtime  
> 第一阶段目标：单模型、单连接、单会话、batch=1、greedy，由 PS 驱动完整 Qwen2.5-0.5B 推理  
> 文档性质：实现顺序、接口定义、代码落点、板端验证和验收标准  
> 当前状态：设计稿，不代表下列功能已经在源码中实现

## 0. 先给结论

当前工程已经具备单算子调用、SD 权重加载、部分常驻权重、PL 端 KV Cache 和 layer-tail 子图，但完整推理循环仍在 Orin。第一版不应继续增加 Orin 端单算子调用，而应把工作重点转到 PS 端：

1. 把模型权重一次性从 SD 加载到 PS DDR，并建立只读权重描述表。
2. 把 RoPE 表也放到 PS DDR，推理热路径不再由 Orin 发送 cos/sin。
3. 在 PS 内实现一个可独立调用的完整单层执行器。
4. 在 PS 内实现单会话 KV 元数据管理。
5. 在 PS 内实现 token 串行的 Prefill 和 Decode。
6. 最终让 Orin 只发送 token ID、生成长度和停止条件，PS 返回生成 token ID。

第一版的硬限制如下：

| 项目 | 第一版限制 |
|---|---:|
| 模型 | Qwen2.5-0.5B，固定一份 |
| batch | 1 |
| 活跃会话 | 1 |
| 调度 | 非抢占，单任务 |
| 采样 | greedy argmax |
| prompt | 最多 36 token |
| prompt 执行方式 | PS 内逐 token Prefill |
| prompt + generated | 最多 64 token |
| KV | PL DDR 固定连续区域 |
| 输出 | token ID，不返回全量 logits |
| 权重加载 | 启动后显式加载一次，推理期间禁止读 SD |
| 调试输出 | 默认关闭，只在 golden 验证时开启 |

这里把“单请求”定义为：系统同一时间只处理一个推理会话。最终正常路径可以是一条 RUN_GENERATE 命令；实现过程中保留 RUN_FULL_LAYER、RUN_PREFILL_BLOCK 和 RUN_DECODE_ONE_TOKEN 作为分层验收接口。

## 1. 当前源码基线与必须先承认的边界

### 1.1 当前真实控制关系

当前正常生成路径位于 orin_runtime/qwen2_generate_fpga.py：

    Orin tokenizer
        -> Orin 的 24 层循环
        -> 每层按模块向 PS 发 TCP 请求
        -> PS 调用对应 PL IP
        -> 中间张量返回 Orin
        -> Orin 再决定下一个模块

这意味着 PS 现在主要是“远程算子分发器”，不是推理调度器。

目标关系应改为：

    Orin tokenizer
        -> 一次发送 prompt token IDs 和生成参数
        -> PS Scheduler
            -> Embedding
            -> 24 x Full Layer
            -> Final RMSNorm
            -> LM Head + Argmax
            -> Decode loop
        -> 返回 generated token IDs
        -> Orin tokenizer.decode

### 1.2 已经可以复用的部分

PS 工程 llm_sd_workspace/llm_app/src 已经有：

- fpga_runtime.c：现有 opcode 分发入口。
- fpga_tcp_server.c：lwIP RAW TCP 收发。
- sd_weight_store.c：FatFs、分层权重加载和状态。
- fpga_buffers.c：activation、workspace、weight、output 静态缓冲区。
- op_embedding.c、op_rmsnorm.c、op_qkv_projection.c、op_rope.c。
- op_kv_cache.c、op_qk_softmax.c。
- op_attention_out_proj.c、op_add.c、op_swiglu_mlp.c。
- op_lm_head.c。
- ip_registry.c：IP 地址注册。

这些 wrapper 应继续保留。新调度器直接在 C 函数层调用它们，不再经过 TCP。

### 1.3 当前高层 opcode 还没有完整实现

fpga_protocol.h 已经声明：

    FPGA_OP_RUN_QWEN_LAYER       = 100
    FPGA_OP_RUN_PREFILL_BLOCK    = 101
    FPGA_OP_RUN_DECODE_ONE_TOKEN = 102

但当前 fpga_runtime.c 中只有 100 被分发，而且实际语义是 layer-tail：

    context
      -> attention output projection
      -> residual add
      -> post RMSNorm
      -> SwiGLU
      -> residual add

101 和 102 当前没有 dispatch case。因此不能把 opcode 已存在误认为功能已实现。

### 1.4 当前 KV 与 Attention 之间仍缺一条板内数据路径

op_kv_cache.c 把 K/V 写入 PL DDR：

    K base = 0x00000000
    V base = 0x00C00000

每个平面约 12 MiB，24 层合计 K+V 约 24 MiB。

但当前 op_qk_softmax.c 仍要求调用者显式传入 K/V 指针。也就是说，QK Attention IP 不能直接根据 layer_id 和 cache_len 读取 PL DDR 中的 KV。

第一版采用两步路线：

1. 功能桥接：KV IP 使用 debug-repeat 输出已有缓存，PS 从重复的 14 个 Q head 中提取第 0 和第 7 个 head，恢复 2 个 compact KV head，再调用当前 QK IP。所有搬运都在板内，不经过 Orin。
2. 性能版本：修改 QK HLS 接口，使其直接接收 k_cache_base、v_cache_base、layer_id、cache_len，彻底去掉 PL DDR 到 PS DDR 的桥接拷贝。

第一步是为了尽快跑通；第二步才是最终架构。

### 1.5 当前 QK 源码与已打包 IP 存在可审计性风险

仓库中的 module/08_qk_softmax/hls/src/m8_attn.h 定义 MAX_T=1、MAX_CL=64；PS wrapper 却允许 query_len 最大为 36，而且当前 Vivado 使用的实例名是 qwen25_attn_bf16。

因此第一版只把 T=1 视为源码可确认路径。Prefill 即使一次收到多个 token，也先在 PS 内按 token 串行执行。只有在找到或恢复 qwen25_attn_bf16 对应 HLS 源码，并完成 C-sim、综合和板测后，才能开启 T>1 的并行 Prefill。

### 1.6 当前链接脚本没有保护固定权重地址

当前 lscript.ld 把普通段、BSS、heap 和 stack 全部放到：

    ORIGIN = 0x00000000
    LENGTH = 0x7FF00000

与此同时，sd_weight_store.c 直接把层权重读到 0x50400000 之后的固定地址。链接器并不知道这些地址已被占用。

当前 ELF 的 BSS 约 455 MiB，暂时没有碰到层权重区不代表安全。实施 PS 常驻模型前，必须先切分 APP_DDR 和 MODEL_DDR。

## 2. 第一版目标架构

### 2.1 组件关系

    +------------------- Orin -------------------+
    | tokenizer / prompt format / text decode   |
    | model_load / generate client              |
    +---------------------+----------------------+
                          | 高层任务协议
                          | token IDs + 参数
                          v
    +--------------------- PS -------------------+
    | TCP adapter                                 |
    | Single-request scheduler                    |
    | Model context / KV context / Request ctx    |
    | Full-layer executor                         |
    | SD loader / buffer plan / telemetry         |
    +-----------+--------------------+------------+
                | AXI-Lite 控制       | AXI master
                v                    v
    +---------------------- PL -------------------+
    | Embedding / RMS / QKV / RoPE / KV / Attn   |
    | OutProj / Add / SwiGLU / LM Head            |
    | PL DDR: K/V cache                           |
    +---------------------------------------------+

### 2.2 PS 必须拥有的状态

PS 运行时从只有 buffers：

    typedef struct {
        fpga_buffer_pool_t buffers;
    } fpga_runtime_t;

扩展为：

    typedef struct {
        fpga_buffer_pool_t buffers;
        fpga_model_context_t model;
        fpga_model_loader_t model_loader;
        fpga_kv_context_t kv;
        fpga_request_context_t request;
        fpga_scheduler_t scheduler;
    } fpga_runtime_t;

四类状态的职责：

- model：模型是否加载、模型形状、权重地址、RoPE 表地址。
- kv：当前 session、当前 cache_len、PL DDR 基址和上限。
- request：prompt、当前 token、已生成 token、停止条件、错误位置。
- scheduler：当前状态、layer_id、token_index、stage、累计时间。

### 2.3 第一版状态机

    BOOT
      -> MODEL_EMPTY
      -> MODEL_LOADING
      -> MODEL_READY
      -> SESSION_READY
      -> PREFILL
      -> DECODE
      -> FINISHED
      -> SESSION_READY

任何 PL 算子失败：

    current state
      -> ERROR
      -> 记录 first_error、layer_id、stage
      -> 返回错误
      -> SESSION_RESET 后才能开始下一次推理

模型加载错误只允许回到 MODEL_EMPTY；推理错误不得清掉已加载模型。

## 3. 实施范围与明确不做的内容

### 3.1 第一版必须完成

- SD 卡挂载和模型一次性预加载。
- PS DDR 固定模型区。
- RoPE 表离线导出、加载和切片。
- T=1 完整单层。
- 24 层 Decode。
- token 串行 Prefill。
- Final RMSNorm、LM Head、argmax。
- 单会话 KV reset、append 和长度校验。
- 高层协议和 Orin 最小客户端。
- golden 对比、错误定位和通信量统计。

### 3.2 第一版不做

- 多请求并发。
- continuous batching。
- paged KV。
- prefix/radix cache。
- beam search、temperature、top-k、top-p。
- 抢占和请求迁移。
- 多模型切换。
- Orin 与 FPGA 的中间激活共享。
- 长度超过 64 的上下文。
- T>1 的 QK 并行 Prefill。

这些限制不是最终能力，只是为了把“PS 真正拥有推理循环”与“性能扩展”解耦。

## 4. 文件级改造清单

以下行号以当前源码为锚点；代码变化后应以函数名为准。

### 4.1 PS 端新增文件

| 新文件 | 职责 |
|---|---|
| llm_sd_workspace/llm_app/src/fpga_model_memory_map.h | PS DDR 固定地址和区间常量 |
| llm_sd_workspace/llm_app/src/fpga_model_memory_map.c | 地址溢出、对齐和重叠校验 |
| llm_sd_workspace/llm_app/src/fpga_model_context.h | 模型形状、权重描述符、状态定义 |
| llm_sd_workspace/llm_app/src/fpga_model_context.c | SD 预加载编排、地址和文件校验 |
| llm_sd_workspace/llm_app/src/fpga_kv_context.h | 单会话 KV 状态 |
| llm_sd_workspace/llm_app/src/fpga_kv_context.c | reset、append 校验、compact 提取 |
| llm_sd_workspace/llm_app/src/qwen_layer_executor.h | 完整单层入口和 stage 定义 |
| llm_sd_workspace/llm_app/src/qwen_layer_executor.c | PS 内部算子链 |
| llm_sd_workspace/llm_app/src/fpga_inference_scheduler.h | 请求、状态机、响应结构 |
| llm_sd_workspace/llm_app/src/fpga_inference_scheduler.c | Prefill、Decode、Generate |
| orin_runtime/ps_scheduler_client.py | 高层模型加载和推理客户端 |
| orin_runtime/ps_single_request_generate.py | tokenizer + 单请求演示程序 |
| tools/export_ps_scheduler_model.py | 权重、RoPE 和 manifest 的统一导出器 |

### 4.2 PS 端已有文件的最小修改点

| 文件 | 当前锚点 | 必要修改 |
|---|---|---|
| fpga_protocol.h | fpga_opcode_t，约第 23 行 | 新增版本化高层 opcode 和 payload 定义 |
| fpga_runtime.h | fpga_runtime_t，约第 10 行 | 挂入 model、kv、request、scheduler |
| fpga_runtime.c | fpga_runtime_init，约第 317 行 | 初始化四类上下文 |
| fpga_runtime.c | dispatch switch，约第 2010 行 | 增加 MODEL、FULL_LAYER、PREFILL、DECODE、GENERATE |
| sd_weight_store.h/.c | 当前固定层地址与 preload 函数 | 统一地址常量、shared 固定地址、RoPE 文件加载 |
| op_lm_head.c | lm_head_weight_storage | 静态大数组改成固定 DDR 指针 |
| op_embedding.c | shared weight 获取逻辑 | 使用 model context 中同一 shared 指针 |
| op_rope.c/.h | op_rope_run | 保留现有 IP 调用，position 由 scheduler 准备切片 |
| op_kv_cache.c/.h | op_kv_cache_update_run | 暴露 bridge 所需的 repeated KV 缓冲和关闭日志 |
| op_qk_softmax.c/.h | attention_run | 第一版复用；后续新增 direct-cache 入口 |
| fpga_tcp_server.c | process_request，约第 361 行 | 高层长任务入队，不在 recv callback 跑完整推理 |
| fpga_tcp_server.c | accept_callback，约第 541 行 | 忙时拒绝第二连接，避免覆盖 g_session |
| fpga_tcp_server.c | transfer_data，约第 591 行 | 每次主循环推进一个 scheduler step |
| lscript.ld | MEMORY，约第 22 行 | 把普通 APP 段限制在 0x40000000 以下 |

### 4.3 Orin 端已有文件的最小修改点

| 文件 | 修改 |
|---|---|
| orin_runtime/protocol.py | 增加与 C 完全一致的 Struct 和 pack/unpack |
| orin_runtime/fpga_runtime_client.py | 增加 model_load、prefill、decode、generate |
| orin_runtime/qwen2_generate_fpga.py | 暂不重构，继续作为旧路径和 golden 基准 |

不要直接把当前 qwen2_generate_fpga.py 改成新路径。保留它作为逐算子 golden，可以显著降低定位难度。

## 5. PS DDR 与 PL DDR 的确定布局

板级资源按 AXU9EGB 手册与当前工程使用方式：

| 资源 | 容量/连接 | 第一版用途 |
|---|---|---|
| PS DDR4 | 4 GiB，PS Bank 504 | 程序、常驻权重、激活、RoPE |
| PL DDR4 | 2 GiB，PL Banks 64/65 | KV Cache |
| MicroSD | 连接 PS SDIO，Bank 501 | 断电模型文件 |

当前链接脚本把低地址约 2 GiB 和高地址 2 GiB 分成两个 region。本方案只在低地址 region 内切分 APP_DDR 与 MODEL_DDR，不依赖高地址 region。

### 5.1 推荐 PS DDR 切分

修改 lscript.ld 的 MEMORY：

    MEMORY
    {
       APP_DDR   : ORIGIN = 0x00000000, LENGTH = 0x40000000
       MODEL_DDR : ORIGIN = 0x40000000, LENGTH = 0x3FF00000
       psu_ddr_1_MEM_0 : ORIGIN = 0x800000000, LENGTH = 0x80000000
       psu_ocm_ram_0_MEM_0 : ORIGIN = 0xFFFC0000, LENGTH = 0x40000
    }

所有原来映射到 psu_ddr_0_MEM_0 的普通 section 改为 APP_DDR。MODEL_DDR 只声明、不承载普通 section；模型加载器按固定地址写入。

修改后必须检查 map 文件：

    1. __bss_end__ < 0x40000000
    2. _heap_end < 0x40000000
    3. 所有普通 section 都不在 MODEL_DDR
    4. ELF 下载后模型区不会被 C runtime 清零

### 5.2 模型固定地址

| 内容 | 起始地址 | 大小 | 结束地址 |
|---|---:|---:|---:|
| shared embedding/lm_head | 0x40000000 | 0x103A8000 | 0x503A8000 |
| 对齐保留 | 0x503A8000 | 0x00058000 | 0x50400000 |
| layer 0..23 | 0x50400000 | 24 × 0x01D00000 | 0x7BC00000 |
| final norm | 0x7BC00000 | 0x00000700 | 0x7BC00700 |
| 对齐保留 | 0x7BC00700 | 0x00000900 | 0x7BC01000 |
| RoPE cos/sin 2048 | 0x7BC01000 | 0x00080000 | 0x7BC81000 |
| 后续保留 | 0x7BC81000 | 约 66.5 MiB | 0x7FF00000 |

shared 精确大小：

    151936 vocab × 896 hidden × 2 bytes = 272269312 = 0x103A8000

24 个 layer slot 沿用当前布局：

    layer_base(layer_id) = 0x50400000 + layer_id * 0x01D00000

总模型固定区到 final norm 结束约 956 MiB，能放进 MODEL_DDR。

### 5.3 每层地址

每层继续使用 sd_weight_store.c 的现有偏移：

| 权重 | offset |
|---|---:|
| WQ | 0x000000 |
| WK | 0x188000 |
| WV | 0x1C0000 |
| BQ | 0x1F8000 |
| BK | 0x1F8700 |
| BV | 0x1F8800 |
| attention out | 0x200000 |
| gate | 0x388000 |
| up | 0xBD8000 |
| down | 0x1428000 |
| input RMS | 0x1C78000 |
| post RMS | 0x1C78700 |

第一版不要改这些偏移，否则现有 SD 文件、wrapper 和测试会同时失效。

### 5.4 PL DDR KV 布局

第一版沿用：

    K cache base = 0x00000000
    V cache base = 0x00C00000
    one plane size = 24 * 2048 * 2 * 64 * 2 = 0x00C00000

推荐把 KV HLS 和未来 direct-cache QK HLS 统一为以下逻辑索引：

    byte_offset =
        ((((layer_id * MAX_SEQ) + position) * NUM_KV_HEADS + kv_head)
          * HEAD_DIM + dim)
         * sizeof(bf16))

注意：仓库当前没有可直接审计的 KV HLS C++ 源码。上式是目标规范，不应在未核对现有 bitstream 实际布局时直接假定。实施前必须从生成该 IP 的工程恢复源码，或使用 debug-repeat 做地址布局验证。

### 5.5 为什么权重不直接全部存进 PL

PL 端 BRAM/URAM 容量远小于约 956 MiB 模型权重，PL DDR 也只有 2 GiB 且还承担 KV。把全部权重放到 PL DDR不会自动更快，关键取决于各 HLS IP 的 AXI master 是否连接到该 DDR、位宽、burst 和仲裁。

第一版最稳妥的分工是：

- SD：断电存储。
- PS DDR：完整常驻权重、RoPE 表、激活和调度状态。
- PL DDR：KV Cache。
- BRAM/URAM：由每个 IP 在计算时缓存 tile。

后续只有在 AXI 性能计数确认 PS DDR 带宽成为瓶颈，并且 PL DDR 端口已经正确接入后，才评估把特定热点权重复制到 PL DDR。

## 6. SD 卡模型目录和 manifest

### 6.1 建议目录

    /qwen25_weights/
            manifest.bin
            shared_embedding_lm_head.fp16.bin
            rope_cos.bf16.bin
            rope_sin.bf16.bin
            final_norm.weight.bf16.bin
            layer00.qkv.wq.bf16.bin
            layer00.qkv.wk.bf16.bin
            ...
            layer00.input_layernorm.weight.bf16.bin
            layer00.post_attention_layernorm.weight.bf16.bin
            ...
            layer23.*

第一版继续使用 sd_weight_store.c 当前的扁平文件命名，不要求合并文件。必须新增的是 manifest 与 RoPE 文件。

### 6.2 manifest 最小字段

不要在裸机端解析 JSON。使用定长 little-endian 二进制结构：

    #define FPGA_MODEL_MANIFEST_MAGIC 0x514D414EU
    #define FPGA_MODEL_FORMAT_VERSION 1U

    typedef struct __attribute__((packed)) {
        uint32_t magic;
        uint32_t format_version;
        uint32_t model_id;
        uint32_t num_layers;
        uint32_t hidden_size;
        uint32_t intermediate_size;
        uint32_t vocab_size;
        uint32_t num_attention_heads;
        uint32_t num_kv_heads;
        uint32_t head_dim;
        uint32_t max_seq_len;
        uint32_t rms_eps_bits;
        uint32_t rope_theta_bits;
        uint32_t file_count;
        uint32_t manifest_crc32;
        uint32_t reserved[17];
    } fpga_model_manifest_t;

header 后紧跟 file_count 个定长条目：

    typedef struct __attribute__((packed)) {
        uint16_t weight_kind;
        uint16_t layer_id;
        uint32_t expected_bytes;
        uint64_t target_addr;
        uint32_t file_crc32;
        uint32_t reserved;
    } fpga_model_file_entry_t;

header 大小为 128 字节，entry 大小为 24 字节。当前文件数为：

    shared 1
    final norm 1
    RoPE 2
    每层 12 个文件 * 24 层
    file_count = 292

weight_kind 与 layer_id 用于由 PS 生成当前扁平文件名。manifest 中的 target_addr 只能用于一致性校验；真正写入地址必须由 fpga_model_memory_map.h 重新计算并要求两者完全相等。不能信任 SD 文件提供一个任意 DDR 目标地址。

manifest_crc32 覆盖：

    crc 字段置 0 后的 128-byte header
    全部 file entries

Qwen2.5-0.5B 固定校验值：

    num_layers         = 24
    hidden_size        = 896
    intermediate_size  = 4864
    vocab_size         = 151936
    num_attention_heads= 14
    num_kv_heads       = 2
    head_dim           = 64
    max_seq_len        = 2048

### 6.3 RoPE 表格式

离线导出 2048 个 position：

    rope_cos.bf16.bin shape = [2048, 64]
    rope_sin.bf16.bin shape = [2048, 64]
    each file bytes = 2048 * 64 * 2 = 0x40000

加载到：

    cos base = 0x7BC01000
    sin base = 0x7BC41000

当前 op_rope_run 要求临时内存布局为：

    [T rows cos][T rows sin]

所以 scheduler 在每次调用前执行：

    row_bytes = 64 * 2
    copy cos[position : position+T] -> rope_scratch
    copy sin[position : position+T] -> rope_scratch + T*row_bytes

然后把 rope_scratch 作为现有 rope_table 参数传给 op_rope_run。不要直接把完整 cos base 传进去，否则 op_rope_run 会错误地把 cos 后面的下一行当成 sin。

### 6.4 模型加载的原子性

model state：

    EMPTY -> LOADING -> READY
                    \-> ERROR

加载期间：

1. 先清 loaded bitmap。
2. 读 manifest 并校验固定形状。
3. 校验目标地址全部位于 MODEL_DDR。
4. 按 shared、layer 0..23、final norm、RoPE 的顺序加载。
5. 每个文件先校验精确字节数。
6. 每个文件加载后计算 CRC32；开发阶段至少做首尾采样校验。
7. 全部成功后才把 state 写成 READY。
8. 任一失败，state=ERROR，禁止推理。

不要边加载边把模型标记为可用，也不要在一次推理中遇到缺失权重时临时从 SD 补读。

## 7. 核心 C 数据结构

### 7.1 权重描述符

fpga_model_context.h：

    typedef enum {
        FPGA_DTYPE_FP16 = 1,
        FPGA_DTYPE_BF16 = 2,
        FPGA_DTYPE_FP32 = 3
    } fpga_dtype_t;

    typedef struct {
        uintptr_t addr;
        uint32_t bytes;
        uint16_t dtype;
        uint16_t layout;
        uint32_t crc32;
    } fpga_weight_desc_t;

    typedef struct {
        fpga_weight_desc_t wq;
        fpga_weight_desc_t wk;
        fpga_weight_desc_t wv;
        fpga_weight_desc_t bq;
        fpga_weight_desc_t bk;
        fpga_weight_desc_t bv;
        fpga_weight_desc_t attn_out;
        fpga_weight_desc_t gate;
        fpga_weight_desc_t up;
        fpga_weight_desc_t down;
        fpga_weight_desc_t rms_input;
        fpga_weight_desc_t rms_post;
    } fpga_layer_weights_t;

描述符只保存地址和元数据，不复制权重。

### 7.2 模型上下文

    typedef enum {
        FPGA_MODEL_EMPTY = 0,
        FPGA_MODEL_LOADING,
        FPGA_MODEL_READY,
        FPGA_MODEL_ERROR
    } fpga_model_state_t;

    typedef struct {
        fpga_model_state_t state;
        uint32_t model_id;
        uint32_t num_layers;
        uint32_t hidden_size;
        uint32_t intermediate_size;
        uint32_t vocab_size;
        uint32_t num_heads;
        uint32_t num_kv_heads;
        uint32_t head_dim;
        uint32_t max_seq_len;
        uint32_t rms_eps_bits;
        uint32_t rope_theta_bits;
        uint32_t loaded_layer_mask;
        fpga_weight_desc_t shared;
        fpga_layer_weights_t layers[24];
        fpga_weight_desc_t final_norm;
        fpga_weight_desc_t rope_cos;
        fpga_weight_desc_t rope_sin;
        fpga_status_t first_error;
    } fpga_model_context_t;

loaded_layer_mask 的低 24 位必须全为 1，且 shared、final、rope 都成功，才能进入 READY。

### 7.3 单会话 KV 上下文

    typedef enum {
        FPGA_SESSION_CLOSED = 0,
        FPGA_SESSION_READY,
        FPGA_SESSION_RUNNING,
        FPGA_SESSION_ERROR
    } fpga_session_state_t;

    typedef struct {
        fpga_session_state_t state;
        uint32_t session_id;
        uint32_t cache_len;
        uint32_t max_seq_len;
        uintptr_t k_base;
        uintptr_t v_base;
        uint32_t last_completed_layer;
    } fpga_kv_context_t;

重要规则：

- cache_len 表示“所有 24 层都已完成的 token 数”。
- 单层执行过程中不能提前增加全局 cache_len。
- 每层 KV IP 返回值必须等于 token_start + token_count。
- 只有当前 token 完成 24 层后，scheduler 才提交 cache_len。
- reset 必须把元数据清零；如果 KV IP 对 start_pos=0 是覆盖写，则第一版无需清整块 PL DDR。

### 7.4 请求上下文

    #define FPGA_MAX_PROMPT_TOKENS 36U
    #define FPGA_MAX_NEW_TOKENS    64U
    #define FPGA_MAX_TOTAL_TOKENS  64U

    typedef struct {
        uint64_t request_id;
        uint32_t session_id;
        uint32_t prompt_len;
        uint32_t prompt_tokens[FPGA_MAX_PROMPT_TOKENS];
        uint32_t max_new_tokens;
        uint32_t eos_token_id;
        uint32_t generated_len;
        uint32_t generated_tokens[FPGA_MAX_NEW_TOKENS];
        uint32_t current_token;
        uint32_t token_index;
        uint32_t layer_id;
        uint32_t stage;
        uint32_t flags;
        fpga_status_t first_error;
        uint32_t error_layer;
        uint32_t error_stage;
    } fpga_request_context_t;

generated_tokens 数组按总长度上限预留 64 项；实际请求仍必须保证：

    prompt_len + max_new_tokens <= 64

### 7.5 Scheduler 状态

    typedef enum {
        FPGA_SCHED_IDLE = 0,
        FPGA_SCHED_PREFILL_EMBED,
        FPGA_SCHED_PREFILL_LAYER,
        FPGA_SCHED_PREFILL_HEAD,
        FPGA_SCHED_DECODE_EMBED,
        FPGA_SCHED_DECODE_LAYER,
        FPGA_SCHED_DECODE_HEAD,
        FPGA_SCHED_FINISH,
        FPGA_SCHED_ERROR
    } fpga_scheduler_state_t;

    typedef struct {
        fpga_scheduler_state_t state;
        uint8_t busy;
        uint8_t response_ready;
        uint16_t reserved;
        uint64_t job_id;
        uint64_t total_start_ticks;
        uint64_t stage_start_ticks;
        uint32_t layer_time_us[24];
        uint32_t prefill_time_us;
        uint32_t decode_time_us;
    } fpga_scheduler_t;

第一版结构固定，避免 malloc。所有数组大小均在编译期确定。

## 8. 高层协议

### 8.1 兼容策略

保留所有现有 opcode，不静默改变 100 的 layer-tail 语义。新增：

    FPGA_OP_RUN_QWEN_FULL_LAYER = 103
    FPGA_OP_RUN_GENERATE        = 104
    FPGA_OP_JOB_STATUS          = 105
    FPGA_OP_MODEL_STATUS        = 206
    FPGA_OP_MODEL_LOAD          = 207
    FPGA_OP_SESSION_RESET       = 208

已有 101、102 正式实现：

    FPGA_OP_RUN_PREFILL_BLOCK    = 101
    FPGA_OP_RUN_DECODE_ONE_TOKEN = 102

等新路径稳定后，再决定是否把 100 重命名为 RUN_QWEN_LAYER_TAIL。不能直接改变 Python 旧客户端所理解的 payload。

### 8.2 统一协议版本

每个新高层 payload 的第一个字段都是：

    uint32_t api_version;

第一版固定：

    FPGA_SCHEDULER_API_VERSION = 1

版本不匹配返回 FPGA_STATUS_BAD_REQUEST，不猜测字段。

### 8.3 模型加载请求

    typedef struct __attribute__((packed)) {
        uint32_t api_version;
        uint32_t model_id;
        uint32_t flags;
        uint32_t expected_manifest_crc32;
    } fpga_model_load_request_t;

flags：

    bit 0 = verify CRC
    bit 1 = force reload

响应：

    typedef struct __attribute__((packed)) {
        uint32_t api_version;
        uint32_t model_state;
        uint32_t loaded_layer_mask;
        uint32_t first_error;
        uint32_t load_time_ms;
        uint32_t manifest_crc32;
    } fpga_model_status_response_t;

MODEL_LOAD 只由 Orin 发一个控制请求；权重数据不经过网络。

### 8.4 完整单层调试请求

    typedef struct __attribute__((packed)) {
        uint32_t api_version;
        uint32_t layer_id;
        uint32_t token_count;
        uint32_t position_start;
        uint32_t cache_len_before;
        uint32_t hidden_bytes;
        uint32_t flags;
        uint32_t reserved;
    } fpga_full_layer_request_t;

payload 紧跟 hidden BF16。第一版要求 token_count=1。

响应：

    typedef struct __attribute__((packed)) {
        uint32_t api_version;
        uint32_t layer_id;
        uint32_t token_count;
        uint32_t cache_len_after;
        uint32_t completed_stage_mask;
        uint32_t hidden_bytes;
        uint32_t failed_stage;
        uint32_t reserved;
    } fpga_full_layer_response_t;

header 后紧跟输出 hidden BF16。这个接口只用于 golden 验证，不用于正常生成。

### 8.5 Prefill 请求

    typedef struct __attribute__((packed)) {
        uint32_t api_version;
        uint32_t session_id;
        uint32_t token_count;
        uint32_t max_total_tokens;
        uint32_t flags;
        uint32_t reserved[3];
    } fpga_prefill_request_t;

随后是 token_count 个 uint32 token ID。

第一版约束：

    1 <= token_count <= 36
    token_count <= max_total_tokens <= 64
    session 必须刚 reset，cache_len 必须为 0

响应：

    typedef struct __attribute__((packed)) {
        uint32_t api_version;
        uint32_t session_id;
        uint32_t cache_len;
        uint32_t selected_token;
        uint32_t stop_reason;
        uint32_t failed_layer;
        uint32_t failed_stage;
        uint32_t reserved;
    } fpga_token_response_t;

selected_token 是 prompt 最后一个 token 完成 final norm 和 LM head 后得到的第一个生成 token。

### 8.6 Decode 请求

    typedef struct __attribute__((packed)) {
        uint32_t api_version;
        uint32_t session_id;
        uint32_t input_token;
        uint32_t expected_position;
        uint32_t eos_token_id;
        uint32_t flags;
        uint32_t reserved[2];
    } fpga_decode_request_t;

校验：

    expected_position == kv.cache_len
    kv.cache_len < 64

响应复用 fpga_token_response_t。

这个接口的通信频率是每生成 token 一次，但中间模块不再经过 Orin。它是最适合 bring-up 的正常接口。

### 8.7 Generate 单任务请求

    typedef struct __attribute__((packed)) {
        uint32_t api_version;
        uint32_t session_id;
        uint32_t prompt_len;
        uint32_t max_new_tokens;
        uint32_t eos_token_id;
        uint32_t flags;
        uint32_t reserved[2];
    } fpga_generate_request_t;

随后是 prompt_len 个 uint32 token ID。

最终响应：

    typedef struct __attribute__((packed)) {
        uint32_t api_version;
        uint32_t session_id;
        uint32_t generated_len;
        uint32_t final_cache_len;
        uint32_t stop_reason;
        uint32_t failed_layer;
        uint32_t failed_stage;
        uint32_t total_time_us;
    } fpga_generate_response_t;

随后是 generated_len 个 uint32 token ID。

停止原因：

    0 = max_new_tokens
    1 = eos
    2 = cancelled
    3 = error

### 8.8 异步 job 规则

RUN_GENERATE 不应在 lwIP recv callback 中直接执行完整推理。收到请求后：

1. 校验 payload。
2. 复制 token IDs 到 request context。
3. 分配单调递增 job_id。
4. scheduler.busy=1。
5. recv callback 返回，让 main loop 继续处理网卡和 TCP timer。
6. transfer_data 每次调用 scheduler_step。
7. 完成后设置 response_ready。
8. transfer_data 调用 prepare_response 和 send_pending。

第一版可以让原连接等待最终响应，不要求额外轮询。JOB_STATUS 主要用于串口或客户端超时后的诊断。

### 8.9 必须新增的错误码

在 fpga_status.h 末尾追加，不能重排现有数值：

    FPGA_STATUS_BUSY
    FPGA_STATUS_MODEL_NOT_READY
    FPGA_STATUS_SESSION_NOT_READY
    FPGA_STATUS_SEQUENCE_LIMIT
    FPGA_STATUS_STATE_MISMATCH
    FPGA_STATUS_MODEL_CORRUPT

所有错误响应都要保留：

    request_id
    failed_layer
    failed_stage
    cache_len

## 9. 激活缓冲区规划

### 9.1 T=1 的实际数据量

| 数据 | 形状 | 字节 |
|---|---|---:|
| hidden/residual | 1 × 896 BF16 | 1792 |
| Q | 14 × 1 × 64 BF16 | 1792 |
| K 或 V | 2 × 1 × 64 BF16 | 256 |
| repeated K 或 V，CL=64 | 14 × 64 × 64 BF16 | 114688 |
| compact K 或 V，CL=64 | 2 × 64 × 64 BF16 | 16384 |
| context | 1 × 896 BF16 | 1792 |
| SwiGLU 输出 | 1 × 896 FP32 | 3584 |
| RoPE scratch | cos+sin，1 × 64 BF16 | 256 |

现有 16 MiB/32 MiB 缓冲区远大于第一版需要。不要新增另一个大静态数组。

### 9.2 推荐 ping-pong

定义以下逻辑 slice：

    activation_a:
        HIDDEN_A       offset 0x000000

    activation_b:
        HIDDEN_B       offset 0x000000

    workspace:
        Q              offset 0x000000
        K              offset 0x010000
        V              offset 0x020000
        Q_ROT          offset 0x030000
        K_ROT          offset 0x040000
        ROPE_SCRATCH   offset 0x050000
        K_REPEAT       offset 0x060000
        V_REPEAT       offset 0x080000
        K_COMPACT      offset 0x0A0000
        V_COMPACT      offset 0x0B0000
        ATTN_WEIGHTS   offset 0x0C0000
        SWIGLU_INPUT   offset 0x100000
        MLP_BF16       offset 0x120000

    output:
        RMS_TEMP       offset 0x000000
        CONTEXT        offset 0x010000
        PROJ_TEMP      offset 0x020000
        MLP_FP32       offset 0x030000

每个 offset 都按 64 byte 对齐。实现一个只做边界检查的 slice helper：

    fpga_status_t fpga_buffer_slice(
        const fpga_buffer_t *parent,
        uint32_t offset,
        uint32_t bytes,
        fpga_buffer_t *out);

helper 必须检查：

    offset <= parent.bytes
    bytes <= parent.bytes - offset
    addr 64-byte aligned

### 9.3 缓存一致性规则

统一约定：

- PS 写、PL 读：启动 IP 前 flush 输入。
- PL 写、PS 读：IP 完成后 invalidate 输出。
- PL 写、下一个 PL IP 直接读同一 DDR：如果两者通过 coherent port 不成立，仍由 PS wrapper 对中间区域做 invalidate/flush；第一版宁可保守。
- 固定只读权重：加载完成后整段 flush 一次，热路径不重复 flush 整个大权重。
- 每个 op wrapper 只处理本 op 的输入输出范围，不 flush 64 MiB 父缓冲。

## 10. 完整单层执行器

### 10.1 Stage 编号

qwen_layer_executor.h：

    typedef enum {
        QWEN_STAGE_INPUT_RMS = 0,
        QWEN_STAGE_QKV,
        QWEN_STAGE_ROPE,
        QWEN_STAGE_KV_UPDATE,
        QWEN_STAGE_KV_BRIDGE,
        QWEN_STAGE_QK_ATTN,
        QWEN_STAGE_ATTN_OUT,
        QWEN_STAGE_ATTN_ADD,
        QWEN_STAGE_POST_RMS,
        QWEN_STAGE_SWIGLU,
        QWEN_STAGE_MLP_CONVERT,
        QWEN_STAGE_MLP_ADD,
        QWEN_STAGE_DONE
    } qwen_layer_stage_t;

接口：

    fpga_status_t qwen_layer_execute_token(
        fpga_runtime_t *runtime,
        uint32_t layer_id,
        uint32_t position,
        fpga_buffer_t *hidden_in_out,
        uint32_t *completed_stage_mask,
        uint32_t *failed_stage);

第一版 hidden_in_out 固定 1 × 896 BF16，函数成功后原地变成下一层 hidden。

### 10.2 单层执行顺序

#### 步骤 1：输入检查

检查：

    model.state == READY
    layer_id < 24
    position < 64
    hidden_in_out.bytes >= 1792
    对应 layer descriptor 全部非空

失败不启动任何 IP。

#### 步骤 2：Input RMSNorm

    input:  HIDDEN_A
    weight: layer.rms_input
    output: HIDDEN_B
    rows:   1
    hidden: 896

HIDDEN_A 仍要保留给 attention residual，不能覆盖。

#### 步骤 3：QKV Projection

    input: HIDDEN_B
    weight: WQ/WK/WV/BQ/BK/BV
    output:
        Q = [1,14,64]
        K = [1,2,64]
        V = [1,2,64]

确认 wrapper 期望的 Q 输出 layout。RoPE IP 需要 Q 为 [B,A,T,D]、K 为 [B,K,T,D]。T=1 时 token-major 与 head-major 容易看起来相同，但扩展到 T>1 前必须明确转换。

#### 步骤 4：准备 RoPE

    position row bytes = 128
    copy cos[position] -> ROPE_SCRATCH
    copy sin[position] -> ROPE_SCRATCH + 128

然后：

    op_rope_run(Q, K, ROPE_SCRATCH, Q_ROT, K_ROT, token_count=1)

当前 rope_params.position_offset 没有写入任何硬件寄存器，不能依赖该字段自动偏移；position 由 PS 选择正确表行来实现。

#### 步骤 5：更新 PL DDR KV

    layer_id    = current layer
    start_pos   = position
    token_count = 1
    flags       = DEBUG_REPEAT

输入：

    K_ROT
    V

输出：

    K_REPEAT
    V_REPEAT
    layer_cache_len

必须检查：

    layer_cache_len == position + 1

reset_session 不应在每层都置位。会话 reset 是独立动作；如果当前 KV IP 只有 flag 语义，则只允许第一个 token 的第一个 layer 触发一次，并验证不会误清其他层。更稳妥的做法是把 reset 从 per-layer update 中移到 fpga_kv_context_reset。

#### 步骤 6：repeated KV 转 compact KV

当前 debug-repeat layout 按 Python 解码逻辑为：

    [1, 14, cache_len, 64]

GQA group size：

    14 / 2 = 7

compact head：

    compact head 0 <- repeated head 0
    compact head 1 <- repeated head 7

分别复制 K 和 V：

    bytes_per_head = cache_len * 64 * 2
    memcpy(K_COMPACT + 0*bytes_per_head,
           K_REPEAT  + 0*bytes_per_head,
           bytes_per_head)
    memcpy(K_COMPACT + 1*bytes_per_head,
           K_REPEAT  + 7*bytes_per_head,
           bytes_per_head)

V 同理。

这是过渡方案。正常构建可命名为 FPGA_KV_BRIDGE_V0，后续 direct-cache IP 完成后关闭。

#### 步骤 7：QK + Softmax + V Sum

    query_len = 1
    key_len   = position + 1
    heads     = 14
    kv_heads  = 2
    head_dim  = 64
    causal    = 0

输入：

    Q_ROT
    K_COMPACT
    V_COMPACT

输出：

    CONTEXT
    ATTN_WEIGHTS

Decode 的 query 只位于最后一个位置，不需要 causal mask。第一版 token 串行 Prefill 也一次只处理当前最后位置，因此同样 causal=0。

#### 步骤 8：Attention Output Projection

    input:   CONTEXT
    weight:  layer.attn_out
    output:  PROJ_TEMP

#### 步骤 9：第一个 Residual Add

    input0: HIDDEN_A
    input1: PROJ_TEMP
    output: HIDDEN_B

此时 HIDDEN_B 是 attention residual 结果。HIDDEN_A 从这一刻起可以覆盖。

#### 步骤 10：Post-Attention RMSNorm

    input:  HIDDEN_B
    weight: layer.rms_post
    output: HIDDEN_A

#### 步骤 11：准备 SwiGLU 输入

当前 SwiGLU IP 的已验证行数可能固定为 36。若 wrapper/IP 要求固定 36 行：

1. 清零 SWIGLU_INPUT 的 36 × 896 × 2 字节。
2. 把 HIDDEN_A 的第一行复制进去。
3. 调用 IP 时 rows 使用其已验证固定值。
4. 只取输出第一行。

若 IP 已支持动态 rows=1，则直接传 HIDDEN_A。两种模式用编译期常量控制，不能靠运行时猜测。

#### 步骤 12：SwiGLU MLP

    input:   normalized hidden
    weights: gate/up/down
    output:  MLP_FP32

当前输出是 FP32。

#### 步骤 13：FP32 转 BF16

逐元素把 896 个 FP32 转为 BF16，写入 MLP_BF16。第一版允许 PS CPU 转换；后续性能分析再决定是否加入 PL 转换 IP 或让 SwiGLU 直接输出 BF16。

转换必须使用与现有 Python/PS wrapper 一致的 round-to-nearest-even，不要简单截断高 16 位。

#### 步骤 14：第二个 Residual Add

    input0: HIDDEN_B
    input1: MLP_BF16
    output: HIDDEN_A

HIDDEN_A 成为下一层输入。

#### 步骤 15：提交结果

成功：

    completed_stage_mask 包含全部 stage
    failed_stage = QWEN_STAGE_DONE
    return OK

失败：

    立即停止后续 stage
    保留第一个错误
    不增加全局 kv.cache_len
    session.state = ERROR

注意：当前层的 KV 可能已经写入 PL DDR。发生后半段错误后禁止继续当前会话，必须 reset 后重跑。

### 10.3 单层伪代码

    status = input_rms(HIDDEN_A, layer.rms_input, HIDDEN_B)
    CHECK_STAGE(INPUT_RMS)

    status = qkv(HIDDEN_B, layer.qkv, Q, K, V)
    CHECK_STAGE(QKV)

    prepare_rope_slice(position, ROPE_SCRATCH)
    status = rope(Q, K, ROPE_SCRATCH, Q_ROT, K_ROT)
    CHECK_STAGE(ROPE)

    status = kv_update(layer_id, position, K_ROT, V,
                       K_REPEAT, V_REPEAT, &layer_cache_len)
    CHECK_STAGE(KV_UPDATE)

    compact_from_repeat(K_REPEAT, K_COMPACT, layer_cache_len)
    compact_from_repeat(V_REPEAT, V_COMPACT, layer_cache_len)
    MARK_STAGE(KV_BRIDGE)

    status = attention(Q_ROT, K_COMPACT, V_COMPACT,
                       CONTEXT, ATTN_WEIGHTS, layer_cache_len)
    CHECK_STAGE(QK_ATTN)

    status = attention_out(CONTEXT, layer.attn_out, PROJ_TEMP)
    CHECK_STAGE(ATTN_OUT)

    status = add(HIDDEN_A, PROJ_TEMP, HIDDEN_B)
    CHECK_STAGE(ATTN_ADD)

    status = post_rms(HIDDEN_B, layer.rms_post, HIDDEN_A)
    CHECK_STAGE(POST_RMS)

    status = swiglu(HIDDEN_A, layer.mlp, MLP_FP32)
    CHECK_STAGE(SWIGLU)

    fp32_to_bf16_rne(MLP_FP32, MLP_BF16, 896)
    MARK_STAGE(MLP_CONVERT)

    status = add(HIDDEN_B, MLP_BF16, HIDDEN_A)
    CHECK_STAGE(MLP_ADD)

    return OK

## 11. 一个 token 的完整模型执行

新增内部函数：

    fpga_status_t qwen_model_execute_token(
        fpga_runtime_t *runtime,
        uint32_t token_id,
        uint32_t position,
        uint32_t run_lm_head,
        uint32_t *selected_token);

执行顺序：

1. 检查 model READY、session READY/RUNNING、position 与 cache_len 一致。
2. Embedding 把 token_id 转成 1 × 896 hidden，写 HIDDEN_A。
3. layer_id 从 0 到 23 调用 qwen_layer_execute_token。
4. 24 层全部完成后提交 kv.cache_len=position+1。
5. 如果 run_lm_head=0，直接返回。
6. Final RMSNorm：HIDDEN_A -> HIDDEN_B。
7. LM Head + argmax：HIDDEN_B -> selected_token。

Embedding 和 LM Head 使用同一个 0x40000000 shared 权重指针。op_lm_head.c 中当前 272269312 字节静态数组必须删除，改为：

    static void *g_lm_head_weight =
        (void *)(uintptr_t)FPGA_MODEL_SHARED_BASEADDR;

对应 state 不再表示“网络分块上传进度”，而表示 model context 是否已经加载 shared 文件。旧网络上传接口可以保留为 debug，但不能再拥有另一份独立权重。

第一版 LM Head 参数：

    return_logits = 0
    return_argmax = 1
    repetition_penalty = disabled
    history_words = 0

只返回 selected_token，不把 151936 个 logits 通过 TCP 发回 Orin。

## 12. Prefill 的逐小步实现

### 12.1 为什么第一版按 token 串行

当前可追溯的 QK HLS 源码只明确支持 T=1。为了避免把 T=36、causal mask 和布局转换三个问题混在一起，第一版收到整个 prompt 后在 PS 内逐 token 计算：

    for position in [0, prompt_len):
        embedding(prompt[position])
        for layer in [0, 24):
            execute_layer(T=1, cache_len=position+1)
        commit cache_len

这种实现 PL 启动次数较多，但不会产生模块级网络通信，功能等价于逐 token 建立 prompt KV。

### 12.2 Prefill 开始前检查

依次检查：

1. model.state == READY。
2. scheduler.busy == 0。
3. 1 <= token_count <= 36。
4. token_count <= 64。
5. 每个 token_id < 151936。
6. session_id 非 0。
7. 当前 session 已 reset，kv.cache_len == 0。
8. 所有必需 IP available。
9. 所有权重 loaded。

检查完成后：

    request.token_index = 0
    request.layer_id = 0
    kv.state = RUNNING
    scheduler.state = PREFILL_EMBED

### 12.3 Prefill 状态推进

PREFILL_EMBED：

    token = prompt_tokens[token_index]
    position = token_index
    op_embedding(token -> HIDDEN_A)
    layer_id = 0
    state = PREFILL_LAYER

PREFILL_LAYER：

    qwen_layer_execute_token(layer_id, position, HIDDEN_A)
    layer_id++

    if layer_id < 24:
        保持 PREFILL_LAYER
    else:
        kv.cache_len = position + 1
        if token_index + 1 < prompt_len:
            token_index++
            state = PREFILL_EMBED
        else:
            state = PREFILL_HEAD

PREFILL_HEAD：

    final_rms(HIDDEN_A -> HIDDEN_B)
    lm_head_argmax(HIDDEN_B -> selected_token)
    generated_tokens[0] = selected_token
    generated_len = 1

如果执行的是单独 RUN_PREFILL_BLOCK，立即完成并返回 selected_token。

如果执行的是 RUN_GENERATE：

    if selected_token == eos:
        state = FINISH
    else if max_new_tokens == 1:
        state = FINISH
    else:
        current_token = selected_token
        state = DECODE_EMBED

### 12.4 Prefill 的提交语义

只有第 24 层成功后才提交全局 cache_len。前 23 层成功、最后一层失败时，session 进入 ERROR，不能把该 position 当成有效 token。

因为各层 PL DDR 对该 token 的写入可能不完整，错误恢复只能：

    SESSION_RESET -> 从 prompt 第 0 个 token 重跑

第一版不做局部层回滚。

## 13. Decode 的逐小步实现

### 13.1 Decode 输入含义

input_token 是上一次 LM Head 选出的 token，但它还没有写入 KV。其 position 必须等于当前 kv.cache_len。

例如：

    prompt_len = 10
    Prefill 完成后 cache_len = 10
    Prefill LM Head 得到 generated[0]
    第一次 Decode 处理 generated[0]，position = 10

### 13.2 Decode 状态推进

DECODE_EMBED：

    position = kv.cache_len
    embedding(current_token -> HIDDEN_A)
    layer_id = 0
    state = DECODE_LAYER

DECODE_LAYER：

    qwen_layer_execute_token(layer_id, position, HIDDEN_A)
    layer_id++

    if layer_id == 24:
        kv.cache_len = position + 1
        state = DECODE_HEAD

DECODE_HEAD：

    final_rms(HIDDEN_A -> HIDDEN_B)
    lm_head_argmax(HIDDEN_B -> next_token)
    generated_tokens[generated_len] = next_token
    generated_len++

    if next_token == eos:
        state = FINISH
    else if generated_len == max_new_tokens:
        state = FINISH
    else if kv.cache_len == 64:
        state = FINISH，stop_reason=sequence_limit
    else:
        current_token = next_token
        state = DECODE_EMBED

### 13.3 cache_len 与 generated_len 的关系

最后一个 selected token 在停止时通常还没有再次送入模型，所以：

    final_cache_len = prompt_len + generated_len - 1

例如 prompt=10、生成 4 个 token：

    Prefill 写入 prompt 10 个 token
    Decode 写入 generated[0..2] 共 3 个 token
    generated[3] 只是最后一次 argmax 结果
    final_cache_len = 13

客户端和验收脚本不得错误地要求 final_cache_len 等于 prompt_len + generated_len。

## 14. Scheduler 的逐步实现

### 14.1 对外函数

fpga_inference_scheduler.h：

    fpga_status_t fpga_scheduler_init(fpga_runtime_t *runtime);

    fpga_status_t fpga_scheduler_submit_generate(
        fpga_runtime_t *runtime,
        uint64_t request_id,
        const fpga_generate_request_t *request,
        const uint32_t *prompt_tokens);

    fpga_status_t fpga_scheduler_step(fpga_runtime_t *runtime);

    uint32_t fpga_scheduler_is_busy(const fpga_runtime_t *runtime);

    uint32_t fpga_scheduler_response_ready(
        const fpga_runtime_t *runtime);

    fpga_status_t fpga_scheduler_build_response(
        fpga_runtime_t *runtime,
        uint8_t *payload,
        uint32_t capacity,
        uint32_t *payload_bytes);

    void fpga_scheduler_release_response(fpga_runtime_t *runtime);

### 14.2 submit_generate

必须按以下顺序：

1. 如果 busy，返回 BUSY。
2. 检查 model READY。
3. 检查 payload 长度精确等于 header + prompt_len × 4。
4. 检查 prompt_len、max_new_tokens 和总长度。
5. 检查 token ID 范围。
6. 清 request context。
7. 复制 prompt，不保存网络 rx_buffer 指针。
8. reset KV session 元数据。
9. 清 timing 和 first_error。
10. 设置 job_id、busy、state=PREFILL_EMBED。

不要在 submit 中启动任何 PL IP。

### 14.3 scheduler_step

第一版每次 step 最多执行一个完整 layer，或一个 embedding/head 操作。这样 main loop 至少每层返回一次，lwIP timer 不会被整个生成任务长期饿死。

    switch (scheduler.state) {
    case PREFILL_EMBED:
        step_prefill_embed();
        break;
    case PREFILL_LAYER:
        step_one_prefill_layer();
        break;
    case PREFILL_HEAD:
        step_prefill_head();
        break;
    case DECODE_EMBED:
        step_decode_embed();
        break;
    case DECODE_LAYER:
        step_one_decode_layer();
        break;
    case DECODE_HEAD:
        step_decode_head();
        break;
    case FINISH:
        busy = 0;
        response_ready = 1;
        kv.state = READY;
        break;
    case ERROR:
        busy = 0;
        response_ready = 1;
        kv.state = ERROR;
        break;
    default:
        break;
    }

如果单个 layer 的阻塞时间仍会影响 TCP，可再把 qwen_layer_execute_token 拆成 stage-level step。第一版先不要增加这层复杂度。

### 14.4 first-error 原则

统一宏：

    #define SCHED_FAIL(runtime_, status_, layer_, stage_) do { \
        if ((runtime_)->request.first_error == FPGA_STATUS_OK) { \
            (runtime_)->request.first_error = (status_); \
            (runtime_)->request.error_layer = (layer_); \
            (runtime_)->request.error_stage = (stage_); \
        } \
        (runtime_)->scheduler.state = FPGA_SCHED_ERROR; \
    } while (0)

只记录第一个错误。后续错误不能覆盖根因。

### 14.5 超时

每个现有 op wrapper 已轮询 ap_done。第一版保留 per-IP timeout，同时增加 job 总超时：

    MODEL_LOAD timeout：按 SD 实测配置，建议客户端至少 10 分钟
    FULL_LAYER timeout：按板测 P99 × 2
    GENERATE timeout：prompt 和 max_new_tokens 的预算总和

job 超时只能在 layer/stage 边界检查，不能在 IP 正在访问 DDR 时强制复位整个系统。

### 14.6 计时

正常响应只保留：

    total_time_us
    prefill_time_us
    decode_time_us

详细 stage timing 放在 runtime 内部，只有 JOB_STATUS 或 debug flag 才返回。不要在每个 stage 使用 xil_printf，因为串口输出会显著污染性能。

## 15. lwIP TCP Server 改造

### 15.1 当前风险

当前 fpga_tcp_server.c 在 recv_callback 中直接进入 process_request，再同步调用 fpga_runtime_dispatch。完整生成如果沿用这个结构，会在很长时间内阻塞 main loop：

    xemacif_input
    tcp_fasttmr
    tcp_slowtmr

因此 RUN_GENERATE 和 MODEL_LOAD 不能直接走当前同步分发。

### 15.2 session 新字段

在 fpga_tcp_session_t 末尾增加：

    struct tcp_pcb *pcb;
    uint8_t in_use;
    uint8_t request_pending;
    uint8_t waiting_async_response;
    uint8_t peer_closed;
    uint64_t pending_request_id;
    uint32_t pending_opcode;

accept_callback：

1. 如果 g_session.in_use 或 scheduler.busy，关闭 newpcb 或返回 ERR_USE。
2. 只有空闲时才 memset g_session。
3. 保存 g_session.pcb = newpcb。
4. 设置 in_use=1。

这一步必须先做。当前代码无条件 memset g_session，第二个连接可能覆盖正在处理的连接状态。

### 15.3 process_request 分流

轻量、短操作继续同步：

    PING
    MODEL_STATUS
    JOB_STATUS
    SESSION_RESET
    现有单算子 debug opcode

长操作入队：

    MODEL_LOAD
    RUN_GENERATE

分层 bring-up 接口可以先同步：

    RUN_QWEN_FULL_LAYER
    RUN_PREFILL_BLOCK
    RUN_DECODE_ONE_TOKEN

当它们稳定后，也可统一改为 scheduler job。

RUN_GENERATE 入队成功后，process_request 不立即 prepare_response，只设置 waiting_async_response=1 并返回 ERR_OK。

### 15.4 transfer_data

当前 transfer_data 只返回 0。改为：

    int transfer_data(void)
    {
        fpga_status_t status;

        if (fpga_model_loader_is_active(&g_vitis_runtime)) {
            status = fpga_model_loader_step(&g_vitis_runtime);
            if (status != FPGA_STATUS_OK &&
                status != FPGA_STATUS_IN_PROGRESS) {
                fpga_scheduler_fail_model_load(
                    &g_vitis_runtime, status);
            }
        } else if (fpga_scheduler_is_busy(&g_vitis_runtime)) {
            (void)fpga_scheduler_step(&g_vitis_runtime);
        }

        if (g_session.waiting_async_response) {
            if (g_session.pending_opcode == FPGA_OP_MODEL_LOAD &&
                fpga_model_loader_response_ready(&g_vitis_runtime)) {
                build_and_send_model_load_response(&g_session);
            } else if (
                g_session.pending_opcode == FPGA_OP_RUN_GENERATE &&
                fpga_scheduler_response_ready(&g_vitis_runtime)) {
                build_and_send_generate_response(&g_session);
            }
        }

        return 0;
    }

如果 fpga_status.h 当前没有 IN_PROGRESS，不需要把它作为网络错误码；也可以把 step 的返回值设计成：

    0 = idle
    1 = progressed
    2 = completed
    negative = failed

关键是“未完成”不能被当成错误响应。

### 15.5 SD 模型加载也要可让步

shared 文件约 260 MiB。现有 read_named_file_to_addr 会在一个函数内把整个文件读完，若 MODEL_LOAD 从网络触发，它仍会阻塞 lwIP。

完整实现应新增 loader context：

    typedef struct {
        FIL file;
        uint8_t active;
        uint8_t file_open;
        uint16_t item_index;
        uint32_t file_offset;
        uint32_t file_bytes;
        uint32_t running_crc32;
        uintptr_t destination;
        char path[128];
    } fpga_model_loader_t;

fpga_model_loader_step 每次最多处理一个 scratch chunk：

1. item_index 指向 manifest 中当前文件。
2. 未打开则 f_open、校验 fsize。
3. f_read 一个 chunk 到 scratch。
4. memcpy 到 destination + file_offset。
5. 更新 CRC 和 file_offset。
6. 当前文件完成则 close、flush 目标范围、校验 CRC、item_index++。
7. 所有文件完成才 model.state=READY。
8. 返回主循环。

第一版 chunk 建议 1 MiB 到 4 MiB。板测后根据一次 f_read 的阻塞时间调整。

为了降低初始实现复杂度，bring-up 也可以在 tcp server 启动前同步 preload；但正常网络版本最终要使用上述 step loader。

### 15.6 响应发送和连接关闭

异步完成后：

1. 使用原 request_id。
2. 生成 response header 与 payload。
3. 调用 send_pending。
4. 等 sent_callback 确认全部 ACK。
5. 清 waiting_async_response。
6. 清 rx_len、expected_len，使连接可选地接收下一条请求。
7. peer 正常关闭时清 pcb 和 in_use，下一连接才能进入。

如果 peer 在任务中关闭：

1. peer_closed=1。
2. 清 pcb 指针，不再 tcp_write。
3. 在当前 layer 完成后的安全边界取消任务。
4. session.state=ERROR。
5. 不清 model。
6. 安全取消完成后清 in_use。
7. 下一次 SESSION_RESET 后允许新请求。

不要在 IP 正运行时释放或重用 activation buffer。

## 16. Orin 高层客户端与 Demo

本节实现 Orin 端的高层协议和单请求演示程序。

### 16.1 protocol.py

新增枚举值必须与 C 一致：

    RUN_PREFILL_BLOCK = 101
    RUN_DECODE_ONE_TOKEN = 102
    RUN_QWEN_FULL_LAYER = 103
    RUN_GENERATE = 104
    JOB_STATUS = 105
    MODEL_STATUS = 206
    MODEL_LOAD = 207
    SESSION_RESET = 208

Python struct：

    MODEL_LOAD_REQUEST = struct.Struct('<IIII')
    GENERATE_REQUEST = struct.Struct('<IIIIIIII')
    GENERATE_RESPONSE = struct.Struct('<IIIIIIII')
    TOKEN_RESPONSE = struct.Struct('<IIIIIIII')

在 C 端和 Python 测试中都断言 ABI 大小：

    C: sizeof(fpga_generate_request_t) == 32U
    Python: GENERATE_REQUEST.size == 32

所有多字节字段固定 little-endian。

### 16.2 ps_scheduler_client.py

最小类：

    class PsSchedulerClient:
        def __init__(self, host, port=50052, timeout=600.0):
            self.runtime = FpgaRuntimeClient(host, port, timeout)

        def ping(self) -> None:
            self.runtime.ping()

        def model_status(self) -> ModelStatus:
            ...

        def model_load(self, model_id=1, verify_crc=True) -> ModelStatus:
            ...

        def session_reset(self, session_id=1) -> None:
            ...

        def prefill(self, token_ids, session_id=1) -> TokenResponse:
            ...

        def decode_one(self, input_token, expected_position,
                       session_id=1, eos_token_id=0) -> TokenResponse:
            ...

        def generate(self, token_ids, max_new_tokens,
                     eos_token_id, session_id=1) -> GenerateResponse:
            ...

client 只发送 token ID，不加载 model.safetensors，不构造中间 tensor。

### 16.3 ps_single_request_generate.py

程序流程：

    tokenizer = AutoTokenizer.from_pretrained(
        model_path, local_files_only=True)

    text = tokenizer.apply_chat_template(
        messages, tokenize=False, add_generation_prompt=True)
    input_ids = tokenizer(text, return_tensors=None)['input_ids']

    client = PsSchedulerClient(host, port, timeout)
    client.ping()

    status = client.model_status()
    if not status.ready:
        status = client.model_load(model_id=1, verify_crc=True)

    client.session_reset(session_id=1)
    result = client.generate(
        token_ids=input_ids,
        max_new_tokens=max_new_tokens,
        eos_token_id=tokenizer.eos_token_id,
        session_id=1)

    print(tokenizer.decode(
        result.generated_tokens,
        skip_special_tokens=True))

建议命令：

    python -m orin_runtime.ps_single_request_generate ^
      --model-path C:\path\to\Qwen2.5-0.5B-Instruct ^
      --host 192.168.8.190 ^
      --port 50052 ^
      --prompt 请介绍一下FPGA ^
      --max-new-tokens 8

正常输出日志只应有：

    ping ok
    model ready
    prompt_tokens=N
    generated_tokens=M
    total_ms=...

不应再出现每层 RMS、QKV、RoPE、KV、QK、MLP 的 TCP 调用统计。

### 16.4 保留旧路径作为 golden

不要删除：

    orin_runtime/qwen2_generate_fpga.py
    orin_runtime/qwen2_module_reference.py
    各个 *_backend.py

它们用于：

- 单算子对比。
- layer-tail 对比。
- 新 full-layer 的输入输出 golden。
- 新 token 路径出现差异时定位第一处分叉。

新 demo 与旧 generator 是两条并行入口，不要在第一版合并。

## 17. 模型导出工具

当前仓库没有一个完整、可复现地生成 SD 调度器模型目录的脚本。应新增：

    tools/export_ps_scheduler_model.py

输入：

    --model-dir 本地 Hugging Face 模型目录
    --output-dir SD 卡 qwen25_weights 目录
    --max-seq-len 2048

输出沿用当前 sd_weight_store.c 文件名：

    shared_embedding_lm_head.fp16.bin
    layer00.qkv.wq.bf16.bin
    layer00.qkv.wk.bf16.bin
    layer00.qkv.wv.bf16.bin
    layer00.qkv.bq.bf16.bin
    layer00.qkv.bk.bf16.bin
    layer00.qkv.bv.bf16.bin
    layer00.attn_out.weight.bf16.bin
    layer00.mlp.gate.fp16.bin
    layer00.mlp.up.fp16.bin
    layer00.mlp.down.fp16.bin
    layer00.input_layernorm.weight.bf16.bin
    layer00.post_attention_layernorm.weight.bf16.bin
    ...
    layer23.*
    final_norm.weight.bf16.bin
    rope_cos.bf16.bin
    rope_sin.bf16.bin
    manifest.bin

导出步骤：

1. 读取 config.json。
2. 校验模型形状完全匹配固定硬件。
3. 读取 model.safetensors。
4. 按当前 IP 的矩阵 layout 转置或重排。
5. 显式转换 dtype。
6. 使用 little-endian 写文件。
7. 每写一个文件记录字节数和 CRC32。
8. 生成 manifest.bin。
9. 重新打开所有输出文件做二次 size/CRC 校验。
10. 输出一份 manifest.txt 供人工查看，但裸机只读 manifest.bin。

shared embedding/lm_head 只有在模型 tie_word_embeddings 语义与当前硬件一致时才能共用同一文件。导出器必须检查配置和实际 tensor，不能仅根据文件名假定。

RoPE 表必须调用与 qwen2_generate_fpga.py 的 rotary_cos_sin 完全一致的公式，并使用 config.json 中的 rope_theta。导出后先在 Python 比较 position 0、1、63、64、2047 的 cos/sin。

## 18. 推荐实施顺序：按这个顺序做，不要跨阶段

### 阶段 0：冻结可复现基线

目标：保证后续差异来自新调度器，而不是旧工程本身不稳定。

小步骤：

1. 保存当前 git status 和 git diff；当前工作区有未提交修改，不覆盖这些文件。
2. 记录当前 Vivado 工程、XSA、bitstream、Vitis 版本和板卡拨码。
3. 记录当前 llm_app.elf 的路径、生成时间和 size。
4. 检查 llm_app.prj 中仍存在 D:/FPGA_PRO/llme_SDWeight_proj 的旧绝对路径。
5. 在当前 C: 工作区重新导入 platform 或修正 Vitis 工程引用，禁止误用旧目录 ELF。
6. 编译未加入 scheduler 的当前 runtime。
7. 下载 bitstream 与 ELF。
8. 串口确认 IP registry 地址与当前 xparameters.h 一致。
9. 运行 PING。
10. 运行 SD_WEIGHT_STATUS。
11. 运行当前 preload-all。
12. 运行 embedding、RMS、QKV、RoPE、KV、QK、layer-tail 最小测试。
13. 用固定 token、固定输入保存各 stage golden。
14. 把结果追加到 docs/fpga_debug_test_log.md。

退出条件：

- 当前旧路径至少能稳定重复三次。
- 确认使用的是刚编译的 ELF。
- 已知失败模块必须先记录，不能把它算作新 scheduler 的回归。

### 阶段 1：先保护内存，不改推理逻辑

目标：模型固定区与程序/BSS 永不重叠。

小步骤：

1. 新增 fpga_model_memory_map.h。
2. 写入 shared、layer base、stride、final、RoPE 的唯一地址常量。
3. 删除 sd_weight_store.c 中重复的裸地址，全部引用该头文件。
4. 修改 lscript.ld，普通段只映射到 APP_DDR。
5. 把 op_lm_head.c 的 272269312 字节静态数组改成固定地址指针。
6. op_embedding.c 继续通过同一 accessor 获取 shared 指针。
7. 编译并生成 map。
8. 检查所有 section 最高地址小于 0x40000000。
9. 检查 ELF BSS 应显著下降，shared 大数组不再计入 BSS。
10. 在 PS 启动时调用 fpga_model_memory_map_validate。
11. validate 检查每个区间起止、溢出、对齐和互不重叠。
12. 仅运行原有 shared load、embedding 和 LM Head 测试。

退出条件：

- map 文件证明 APP_DDR 与 MODEL_DDR 分离。
- shared 文件能写到 0x40000000。
- embedding 和 LM Head 使用同一地址且结果与旧版一致。

### 阶段 2：模型上下文、manifest 和 RoPE

目标：一次加载后，热路径不访问 SD。

小步骤：

1. 新增 tools/export_ps_scheduler_model.py。
2. 先只实现 config 形状校验。
3. 再复用或补齐现有权重导出逻辑。
4. 导出 rope_cos、rope_sin。
5. 生成 manifest.bin 和人类可读 manifest.txt。
6. 新增 fpga_model_context.h/.c。
7. 把当前 sd_weight_store 的 loaded 状态映射到 model context。
8. 增加 manifest 读取与字段校验。
9. 增加每个权重 descriptor。
10. 增加 RoPE 两个 descriptor。
11. 实现同步 preload 版本，先用于 bring-up。
12. 每加载一个文件输出一条 UART 进度，完成后默认关闭详细输出。
13. 实现 MODEL_STATUS。
14. 在 Python 端验证 loaded mask、字节数和 CRC。
15. 再把同步读取拆成 chunk-level model_loader_step。

退出条件：

- 上电后只加载一次。
- READY 前任何推理 opcode 都返回 MODEL_NOT_READY。
- READY 后拔掉或不再访问 SD 也不影响已开始的推理。
- RoPE position 0、1、63 与 Python golden 一致。

### 阶段 3：缓冲 slice 与 RoPE T=1

目标：建立可审计的板内中间张量地址。

小步骤：

1. 在 fpga_buffers.h/.c 增加 fpga_buffer_slice。
2. 按第 9 节定义所有 slice 常量。
3. runtime init 时一次性创建 slice descriptor。
4. 对每个 slice 做越界和 64-byte 对齐断言。
5. 实现 prepare_rope_slice(position=0)。
6. 直接调用现有 op_rope_run，T=1。
7. 与当前 Orin RoPE backend 对比。
8. 测 position=1、2、63。
9. 确认 rope_params.position_offset 不再承担实际寻址。
10. 关闭 RoPE wrapper 每次调用的地址打印。

退出条件：

- 四个 position 的 Q_ROT、K_ROT 均通过 golden。
- 连续执行 100 次没有地址漂移或 cache 问题。

### 阶段 4：完整单层 T=1

目标：单个 TCP 请求只提供输入 hidden，PS 内完成整个 layer。

小步骤：

1. 新增 qwen_layer_executor.h/.c。
2. 先接 Input RMS，stage-stop 在 RMS 后返回 debug tensor。
3. 接 QKV，分别校验 Q/K/V。
4. 接 RoPE，校验 Q_ROT/K_ROT。
5. 接 KV update，确认 layer_cache_len。
6. 打开 debug-repeat，取得 K_REPEAT/V_REPEAT。
7. 实现 repeated 到 compact 的 head 0/head 7 提取。
8. 与 Orin compact KV cache 对比。
9. 接 QK Attention，先测 position=0。
10. 再测 position=1、2、63。
11. 接 attention out projection。
12. 接第一个 residual add。
13. 接 post RMS。
14. 接 SwiGLU。
15. 接 FP32 到 BF16 转换。
16. 接第二个 residual add。
17. 增加 opcode 103 dispatch。
18. Python 增加 full_layer pack/unpack。
19. layer 0、position 0 与 golden 对比。
20. layer 0、连续 position 0..3 对比。
21. 对 layer 0..23 分别做独立 position 0 对比。

退出条件：

- stage mask 完整。
- 任何 stage 失败都能报告 layer 和 stage。
- layer 0..23 的单 token 输出均达到数值阈值。
- 网络 payload 中不再出现 Q/K/V/context/MLP 中间张量。

### 阶段 5：24 层 token 闭环

目标：PS 输入一个 token ID，输出下一个 token ID。

小步骤：

1. 新增 qwen_model_execute_token。
2. 接 Embedding，得到 HIDDEN_A。
3. 先只执行 layer 0，返回 hidden 做 golden。
4. 逐步把上限扩成 2、4、8、16、24 层。
5. 每次扩展时记录第一处分叉层。
6. 24 层后接 final RMS。
7. 接 LM Head，关闭 logits 返回，只保留 argmax。
8. 对一个固定 token、position=0 比较 selected token。
9. 对多个固定 token 重复。
10. 实现 fpga_kv_context_reset。
11. 每次测试前 reset，避免旧 KV 污染。
12. 连续处理 token 0、token 1，检查 cache_len 从 0 到 1、2。

退出条件：

- 单 token 24 层能稳定完成。
- selected token 与软件 golden 一致。
- 重复 reset 后结果确定。

### 阶段 6：先实现 Prefill/Decode 高层命令

目标：先用易调试的 1 次 Prefill + 每 token 1 次 Decode 替换模块级通信。

小步骤：

1. 实现 SESSION_RESET opcode。
2. 实现 RUN_PREFILL_BLOCK payload 校验。
3. Prefill 先测试 prompt_len=1。
4. 再测试 prompt_len=2、4、8、36。
5. 每个 prompt token 在 PS 内串行走 24 层。
6. 只对最后一个 prompt hidden 执行 final RMS 和 LM Head。
7. 返回第一个 selected token。
8. 实现 RUN_DECODE_ONE_TOKEN。
9. 强制 expected_position 等于 cache_len。
10. 用 Prefill 返回 token 作为第一次 Decode 输入。
11. 连续 Decode 1、2、4、8 次。
12. 加入 EOS 停止判断。
13. 加入 sequence limit 判断。
14. 新建 ps_scheduler_client.py 的 prefill/decode 方法。
15. 新建一个不加载 safetensors 的 Orin demo。
16. 统计网络请求数和字节数。

退出条件：

- prompt 通过一条 Prefill 命令完成。
- 每个生成 token 只产生一条 Decode 命令。
- 中间激活和权重不经过网口。
- 8-token 输出与旧 generator 的 greedy 结果一致。

### 阶段 7：RUN_GENERATE 单任务调度

目标：Orin 只发一次生成任务，PS 完成 Prefill 和完整 Decode loop。

小步骤：

1. 新增 fpga_inference_scheduler.h/.c。
2. 把阶段 6 已验证的同步函数拆成 state step。
3. 每次 scheduler_step 最多执行一个 layer。
4. 在 fpga_tcp_session_t 保存 pcb 和 async request 信息。
5. accept_callback 加 busy 保护。
6. process_request 对 RUN_GENERATE 只做校验和 submit。
7. transfer_data 驱动 scheduler_step。
8. 完成时由 transfer_data 构造最终响应。
9. 客户端连接等待最终 generated token 列表。
10. 测 max_new_tokens=1。
11. 测 max_new_tokens=2、4、8。
12. 测第一步就 EOS。
13. 测运行时客户端断开。
14. 测任务中第二个连接进入，必须返回 BUSY 或被拒绝。
15. 测完成后下一次 SESSION_RESET 和新任务。
16. 默认关闭 stage UART 日志。

退出条件：

- 一条 RUN_GENERATE 完成整个推理。
- Orin 端不加载模型权重。
- 网络上只有 token IDs、参数和最终 token IDs。
- main loop 在每层之间继续处理 lwIP。

### 阶段 8：替换 KV bridge 为 QK direct-cache

目标：消除 PL DDR -> PS DDR repeated KV -> compact KV 的过渡搬运。

这一步需要 HLS/Vivado，不与阶段 4 到 7 混做。

HLS 顶层建议接口：

    void qwen25_attn_cache_bf16(
        bf16_t *q,
        bf16_t *k_cache,
        bf16_t *v_cache,
        bf16_t *context,
        uint32_t layer_id,
        uint32_t query_position,
        uint32_t cache_len,
        uint32_t max_seq_len);

小步骤：

1. 找回当前 qwen25_attn_bf16 的真实 HLS 源码。
2. 用 debug-repeat 验证 KV DDR 实际 layout。
3. 把 layout 写成 KV IP 与 QK IP 共用的头文件/规范。
4. QK HLS 先只支持 T=1、CL<=64。
5. HLS C-sim 比较 position 0、1、63。
6. HLS co-sim。
7. 导出新 IP，保留旧 IP 版本号。
8. 在 Vivado 把 QK m_axi 连接到可访问 PL DDR 的互连。
9. 检查地址宽度、burst、时钟和 reset。
10. 重新生成 bitstream 和 XSA。
11. 更新 Vitis platform 与 xparameters.h。
12. 新增 op_qk_softmax_direct_cache_run。
13. qwen_layer_executor 用编译开关选择 bridge 或 direct。
14. 先对比两条板内路径 context。
15. direct 路径稳定后关闭 KV debug-repeat。
16. 删除热路径中的 K_REPEAT、V_REPEAT、K_COMPACT、V_COMPACT 使用。
17. 保留 bridge 作为诊断构建，暂不删除代码。

direct-cache wrapper 的 K base 可能合法地等于 0x00000000。这里的 0 是 PL MIG AXI 地址，不是 PS 的空指针语义；参数校验必须区分 AXI 地址值与 C host pointer。

退出条件：

- direct 与 bridge 的 context 在阈值内一致。
- 正常路径 KV IP 不输出 debug-repeat。
- QK 直接按 layer_id、position、cache_len 读取 PL DDR。
- 每 token 的 PS memcpy 和 cache maintenance 明显下降。

## 19. 源码目录、Vitis 编译与板端部署

### 19.1 先确定唯一源码源

仓库当前同时存在：

    ps_runtime/src 与 ps_runtime/include
    llm_sd_workspace/llm_app/src

两份内容并不完全相同；当前 SD 权重和 layer-tail 最新实现位于 llm_sd_workspace/llm_app/src。本次 scheduler 实施先以该目录为唯一开发源。

规则：

1. 不要同时手工改两份相同文件。
2. Vitis app 必须直接引用或复制自唯一开发源。
3. 每次编译前比较 Vitis 实际 source 与 Git source。
4. 新路径板测稳定后，再决定把 llm_app/src 同步回 ps_runtime 作为长期维护源。
5. 最终应提供一个单向同步脚本，禁止双向复制。

### 19.2 当前 Vitis 路径风险

当前工程元数据和 system debugger 脚本仍包含旧绝对路径：

    D:/FPGA_PRO/llme_SDWeight_proj/...

仓库 README 又记录了另一份已验证工作区：

    D:/FPGA_PRO/llme_workspace

而本次分析的 Git 工作区是：

    C:/Users/makiyo/Desktop/每日思考/Fpga_deploy_qwen25

因此每次构建前必须检查：

- llm_app.prj 的 location 与 platform。
- .project、.cproject 的 linked resource。
- systemdebugger TCL 中 bit、XSA、FSBL、ELF 路径。
- Vitis Console 实际编译的源文件绝对路径。
- 输出 ELF 的 LastWriteTime。

不要仅因为 Vitis 显示 Build Success 就认为编译了当前源码。

### 19.3 添加新 C 文件

在 Vitis llm_app 中加入：

    fpga_model_memory_map.c
    fpga_model_context.c
    fpga_kv_context.c
    qwen_layer_executor.c
    fpga_inference_scheduler.c

并加入对应头文件路径。

如果 Vitis 使用自动生成 makefile：

1. 在 IDE 中 Add Existing Sources。
2. Clean Project。
3. 重新 Generate BSP。
4. Build Project。
5. 检查 Debug/src/subdir.mk 是否出现所有新 C 文件。

不要直接只改自动生成的 subdir.mk；下一次 clean 会覆盖。

### 19.4 BSP 检查

必须启用：

    lwIP RAW API
    xilffs / FatFs
    SDPS driver
    XTime
    cache API

检查 FF_VOLUMES 与当前 0:/、1:/、2:/ 探测逻辑一致。确认长文件读取支持 272269312 字节，文件大小字段不是 16 bit。

### 19.5 编译检查

每次 Build 后执行：

1. 查看 warning，packed struct、pointer truncation 和 format warning 必须清零。
2. 确认 A53 使用 64-bit 地址类型 uintptr_t。
3. 生成 ELF size。
4. 生成 map。
5. 确认 BSS 不再包含 lm_head_weight_storage。
6. 确认 APP_DDR 最高使用地址小于 0x40000000。
7. 确认没有 section 放进 MODEL_DDR。
8. 确认新增 opcode 的 C/Python 数值一致。
9. 确认 release 构建关闭 FPGA_TRACE。

当前软件观察到的控制基址如下；最终必须以本次 XSA 生成的 xparameters.h 和启动时 registry 为准：

| IP | 当前基址 |
|---|---:|
| RMSNorm | 0xA0000000 |
| Attention Out | 0xA0010000 |
| Residual Add | 0xA0020000 |
| QKV | 0xA0030000 |
| RoPE | 0xA0040000 |
| QK Attention | 0xA0050000 |
| Embedding | 0xA0080000 |
| LM Head | 0xA2000000 |
| SwiGLU | 0xA6000000 |
| KV control | 0xB0000000 |
| KV control_r | 0xB0010000 |

### 19.6 JTAG 下载

现有 systemdebugger_llm_app_system_standalone.tcl 显示工程使用 Vitis 2021.1，下载顺序为：

1. connect 到 hw_server。
2. reset system。
3. 下载 llm_wrapper.bit。
4. loadhw 当前 llm_wrapper.xsa。
5. 选择 A53#0。
6. 下载 fsbl.elf 并运行到 XFsbl_Exit。
7. reset A53#0。
8. 下载刚构建的 llm_app.elf。
9. con 启动。

使用前把脚本中的以下内容更新到当前机器：

    Vitis 安装目录
    JTAG cable filter
    bit 路径
    XSA 路径
    FSBL 路径
    llm_app.elf 路径

如果第一阶段没有修改 PL IP，只改 PS scheduler，则可以沿用已经验证的 bitstream，但仍必须使用与它匹配的 XSA/BSP。阶段 8 修改 QK IP 后，bitstream、XSA、platform 和 ELF 必须作为一组全部更新。

### 19.7 SD 卡准备

1. 使用当前 BSP 支持的 FAT 文件系统格式化分区。
2. 在分区根目录创建 qwen25_weights。
3. 复制导出器产生的全部文件。
4. 在 PC 端运行二次 CRC 校验。
5. 安全弹出 SD 卡。
6. 断电后插入开发板。
7. 上电或 JTAG 启动。
8. 串口确认 mount drive、base_dir 和 manifest。
9. 模型 READY 后才启动推理测试。

sd_weight_store.c 当前会搜索：

    qwen25_weights/
    根目录
    QWEN25_WEIGHTS/
    qwen25/

为避免拿错旧文件，scheduler 版本只建议保留 qwen25_weights/ 一份，并在 status 中返回实际 base_dir 与 manifest CRC。

### 19.8 上电后的预期串口

建议只保留阶段性日志：

    runtime init ok
    IP registry ok
    TCP server 192.168.8.190:50052
    model load started
    model load progress item=X/Y bytes=A/B
    model ready crc=...
    request accepted id=...
    request finished tokens=N total_us=...

release 模式不打印每个 op 的寄存器地址、轮询进度和大 payload 发送进度。

## 20. 测试与验收

### 20.1 建议新增测试脚本

| 脚本 | 目的 |
|---|---|
| tools/test_ps_scheduler_protocol.py | C/Python opcode、struct size、pack/unpack |
| tools/test_ps_model_export.py | 文件大小、dtype、CRC、RoPE |
| tools/test_ps_model_load.py | MODEL_LOAD/STATUS 与错误文件 |
| tools/test_ps_full_layer.py | 单层、stage-stop、数值对比 |
| tools/test_ps_prefill_decode.py | Prefill + N 次 Decode |
| tools/test_ps_generate.py | 单 RUN_GENERATE 端到端 |
| tools/test_ps_scheduler_errors.py | busy、越界、断线、错误恢复 |

### 20.2 不上板即可完成的测试

#### 协议 ABI

检查：

- 所有 opcode 数值唯一。
- C struct 与 Python Struct 字节数一致。
- little-endian 固定样例的十六进制完全一致。
- payload 少 1 字节、长 1 字节都被拒绝。
- token_count 与实际 token 数不一致被拒绝。
- 未知 api_version 被拒绝。

#### 地址布局

用 host 测试或编译期断言检查：

- 所有加法无 uint32/uintptr_t 溢出。
- shared 结束地址是 0x503A8000。
- layer 24 结束地址是 0x7BC00000。
- final norm 结束地址是 0x7BC00700。
- RoPE 结束地址小于 0x7FF00000。
- 任意两个权重区间不重叠。
- APP_DDR 与 MODEL_DDR 不重叠。

#### 导出器

检查：

- 所有文件精确大小。
- manifest 中 CRC 与文件一致。
- 同一模型重复导出得到相同哈希。
- BF16/FP16 不是 NumPy 原生字节序误写。
- layer 0 和 layer 23 的每类权重首尾样本与 safetensors 对应。

### 20.3 板端测试顺序

严格按以下顺序，前一项失败不继续：

1. PING。
2. IP registry。
3. MODEL_STATUS 为 EMPTY。
4. MODEL_LOAD。
5. MODEL_STATUS 为 READY。
6. shared 权重首尾采样。
7. layer 0 和 layer 23 权重采样。
8. final norm 采样。
9. RoPE position 0/1/63。
10. SESSION_RESET。
11. FULL_LAYER layer 0、position 0。
12. FULL_LAYER layer 1..23、position 0。
13. 24 层单 token。
14. PREFILL prompt_len=1。
15. PREFILL prompt_len=2。
16. PREFILL prompt_len=8。
17. DECODE 1 token。
18. DECODE 连续 8 token。
19. RUN_GENERATE 1 token。
20. RUN_GENERATE 8 token。
21. EOS。
22. sequence limit。
23. 第二请求 busy。
24. 客户端中途断开。
25. reset 后重跑。
26. 连续运行 100 次短请求。

### 20.4 Golden 数据生成

旧 Orin 路径对同一模型、同一 prompt、同一 greedy 配置保存：

    token_id
    embedding output
    每层 input RMS
    Q/K/V
    Q_ROT/K_ROT
    compact KV
    attention context
    attention output projection
    两次 residual
    post RMS
    MLP output
    layer output
    final RMS
    selected token

每个文件同时保存：

    shape
    dtype
    layout
    position
    layer_id
    SHA256

不带元数据的裸 .npy 很容易在 T/H/D 排列上误用。

### 20.5 数值判定

第一版不要只看最终文本。每个 stage 至少检查：

    shape 正确
    全部 finite
    mean absolute error
    max absolute error
    cosine similarity

阈值应以当前已验证单算子路径为基线。建议初始报警线：

    cosine similarity >= 0.999
    mean absolute error <= 0.02

max absolute error 对 softmax、MLP 单独记录，不用一个阈值覆盖所有 stage。最终硬指标：

- compact KV 从 repeated 提取后应与对应 BF16 K/V bit-exact。
- cache_len 必须 exact。
- stage mask 必须 exact。
- greedy selected token 必须 exact。
- 固定短 prompt 的 8-token 序列必须 exact。

如果最终 token 不同，从第一处分叉 stage 修复，不能通过放宽最终文本判断掩盖。

### 20.6 通信量验收

三条路径分别统计：

| 路径 | 预期请求数 |
|---|---:|
| 旧模块级路径 | 每层多个请求，数量随层数和 token 数快速增长 |
| Prefill + Decode bring-up | 1 + generated_len - 1 |
| RUN_GENERATE | 1 |

RUN_GENERATE 的请求字节应近似：

    32-byte request header
    32-byte generate metadata
    4 * prompt_len token IDs

响应字节应近似：

    32-byte response header
    32-byte generate metadata
    4 * generated_len token IDs

抓包或客户端计数中不应出现：

    hidden
    Q/K/V
    RoPE table
    context
    MLP output
    weight
    logits

### 20.7 性能验收

模型加载时间单独统计，不计入推理：

    model_load_ms
    SD MiB/s

推理统计：

    prefill_ms
    time_to_first_token_ms
    decode_total_ms
    inter_token_latency_ms
    tokens_per_second
    per_layer_us
    per_stage_us，debug only
    TCP bytes/request count
    PS memcpy bytes

第一版性能目标不是立刻超过 Orin，而是先做到：

1. 模块级 TCP 往返归零。
2. 权重热路径 SD 读取归零。
3. 正常路径不返回大张量。
4. 延迟波动可解释到 layer/stage。
5. direct-cache 版本比 bridge 版本减少 KV 搬运。

### 20.8 故障注入

必须主动验证：

| 故障 | 预期 |
|---|---|
| manifest 缺失 | MODEL_CORRUPT，不能 READY |
| shared 大小错误 | load 失败，报告文件和 expected/actual |
| layer 17 文件 CRC 错 | loaded mask 不完整，不能推理 |
| token_id=151936 | BAD_REQUEST，不启动 IP |
| prompt_len=0 | BAD_REQUEST |
| prompt_len=37 | BAD_REQUEST |
| 总长度=65 | SEQUENCE_LIMIT |
| expected_position 错 | STATE_MISMATCH |
| model 未 READY 就 generate | MODEL_NOT_READY |
| 第二请求到达 | BUSY，不覆盖第一请求 |
| 某 IP timeout | session ERROR，保留 model |
| 任务中断线 | layer 边界取消，要求 reset |

## 21. 第一版 Definition of Done

以下全部满足，才算“PS 调度完整推理已实现”：

- [ ] 链接脚本已隔离 APP_DDR 与 MODEL_DDR。
- [ ] shared 权重不再是超大 BSS 数组。
- [ ] SD 模型文件有 manifest、size 和 CRC。
- [ ] 模型只加载一次，READY 后热路径不读 SD。
- [ ] RoPE 表由 PS DDR 提供，不由 Orin 发送。
- [ ] 完整单层 T=1 在 PS 内闭环。
- [ ] PL DDR KV 的 reset、append、cache_len 由 PS 管理。
- [ ] 24 层 token 执行在 PS 内闭环。
- [ ] Final RMS 和 LM Head/argmax 在 PS 内完成。
- [ ] Prefill 在 PS 内逐 token 完成。
- [ ] Decode loop 在 PS 内完成。
- [ ] 一条 RUN_GENERATE 能返回全部 generated token IDs。
- [ ] Orin 新 demo 不读取 model.safetensors。
- [ ] 正常网络 payload 只有 token IDs 和控制字段。
- [ ] 与旧路径固定 8-token greedy 输出一致。
- [ ] 错误能定位到 layer/stage。
- [ ] busy、断线、reset 行为已验证。
- [ ] 连续 100 次短请求无状态泄漏。

## 22. 主要风险与排查顺序

### 22.1 风险表

| 风险 | 现象 | 首先检查 |
|---|---|---|
| Vitis 编译了旧目录 | 修改不生效、日志还是旧版 | ELF 时间、Console 源路径、llm_app.prj |
| linker 覆盖模型区 | 加载后随机崩溃或权重变化 | map、BSS end、0x40000000 边界 |
| visible HLS source 不是 bitstream source | T、dtype、寄存器行为对不上 | component.xml、driver 头、导出工程 |
| FP16/BF16 混淆 | 数值从首个重算子开始异常 | 文件 dtype、IP 顶层类型、打包函数 |
| Q/K/V layout 混淆 | T=1 可过、T>1 失败 | B,T,H,D 到 B,H,T,D 的实际索引 |
| RoPE sin 地址错误 | position 0 可能正常，后续错误 | scratch 中 cos 后是否紧接当前 sin |
| KV reset 语义错误 | layer 间 cache 被清、长度不一致 | reset flag 的实际 HLS 行为 |
| KV layout 错误 | attention 从 position 1 开始错误 | debug-repeat 与 compact head 映射 |
| PL DDR base 0 被当 null | direct-cache 参数被拒绝 | wrapper 是否允许 AXI 地址 0 |
| cache maintenance 错误 | 首次正确、重复运行错误 | flush/invalidate 的方向和范围 |
| recv callback 阻塞 | TCP 超时、连接断开 | 是否在 callback 内跑模型/大文件 |
| 第二连接覆盖 g_session | 第一请求异常、响应 ID 错 | accept busy 保护 |
| UART 日志过多 | 性能极慢且抖动大 | FPGA_TRACE 是否关闭 |
| shared 权重并非真正 tied | embedding 正确、LM Head 错 | config 和 tensor 是否同一权重 |

### 22.2 dtype 风险必须优先核对

仓库可见的 m5_rope.cpp 与 m8_attn.cpp 使用 hls_half，而 PS runtime 和打包 IP 名称使用 BF16 语义。不能据此直接认定当前 bitstream 接收 IEEE FP16 或 BF16。

在编写 scheduler 前，必须用已经通过的固定输入确认：

1. Orin 发出的 16 bit 编码是什么。
2. IP 顶层实际使用的 16 bit 编码是什么。
3. 输出解码方式是什么。
4. 当前 qwen25_rope_bf16 和 qwen25_attn_bf16 的真实生成源在哪里。

若现有板测已经证明 BF16 正确，以板测和实际打包 IP 为准，但必须把对应源补回仓库。

### 22.3 问题定位顺序

端到端 token 不一致时按以下顺序查，不要从 LM Head 倒猜：

    模型 CRC
      -> Embedding
      -> Input RMS
      -> QKV
      -> RoPE
      -> KV append
      -> compact extraction
      -> Attention
      -> Attention Out
      -> Residual 1
      -> Post RMS
      -> SwiGLU
      -> FP32/BF16 convert
      -> Residual 2
      -> 下一层
      -> Final RMS
      -> LM Head

找到第一处不一致后停止，后面的差异通常只是传播结果。

### 22.4 链接脚本持久化

lscript.ld 带有自动生成标记，Vitis 重新生成工程可能覆盖手工修改。最终要：

1. 把自定义 lscript.ld 纳入受控源码。
2. 在 app linker settings 显式选择它。
3. 增加构建后 map 检查脚本。
4. 发现 APP_DDR 超过 0x40000000 时让构建失败。

## 23. 当前调度开发应着重什么

当前优先级不是 paged KV、continuous batching，也不是先把权重搬进 PL DDR。应按以下顺序投入：

### P0：状态所有权

PS 必须真正拥有：

    model READY/ERROR
    session READY/RUNNING/ERROR
    cache_len
    token position
    layer_id
    stage
    first error

如果这些状态仍由 Orin 推断，PS 就还不是调度器。

### P1：完整执行图

先让一个 token 的：

    Embedding -> 24 Layers -> Final RMS -> LM Head

全部在 PS 内完成。这个闭环比一次优化某个算子更重要。

### P2：切断中间数据通信

Orin 只保留：

    tokenizer
    prompt token IDs
    生成参数
    最终 token decode

Q/K/V、hidden、context、MLP、weight 都不得出板。

### P3：把临时桥接替换为板内直读

完整闭环正确后，优先改 QK 直接读 PL DDR KV。这是当前架构中最明确的板内冗余搬运。

### P4：最后再做吞吐调度

只有单请求正确、可测、可恢复后，再扩展：

    T>1 Prefill
    CL>64
    多 session slot
    continuous batching
    paged KV
    prefix cache

## 24. 建议的第一个代码变更批次

第一批不要一次实现全部 scheduler。只做“内存安全和统一权重地址”，不需要修改 bitstream。

### 批次 1 修改文件

1. 新增 llm_sd_workspace/llm_app/src/fpga_model_memory_map.h。
2. 新增 llm_sd_workspace/llm_app/src/fpga_model_memory_map.c。
3. 修改 llm_sd_workspace/llm_app/src/lscript.ld。
4. 修改 llm_sd_workspace/llm_app/src/sd_weight_store.c。
5. 修改 llm_sd_workspace/llm_app/src/op_lm_head.c。
6. 如 accessor 签名变化，最小修改 op_lm_head.h。

### 批次 1 唯一新增函数

    fpga_status_t fpga_model_memory_map_validate(void);

该函数验证第 5 节全部区间。不要在这个批次加入 scheduler、协议或新网络行为。

### 批次 1 验收

- Vitis 当前源路径已确认。
- Build 成功。
- map 中普通 section 小于 0x40000000。
- BSS 不含 272269312 字节 shared 数组。
- shared load 成功。
- Embedding 输出与旧版一致。
- LM Head selected token 与旧版一致。
- 原有单算子和 layer-tail 协议不受影响。

### 批次 2

只做：

    manifest
    model context
    RoPE 表
    MODEL_STATUS/MODEL_LOAD

### 批次 3

只做：

    buffer slice
    qwen_layer_executor T=1
    RUN_QWEN_FULL_LAYER

### 批次 4

只做：

    KV context
    token-serial Prefill
    Decode one token

### 批次 5

只做：

    cooperative RUN_GENERATE
    lwIP async response
    Orin 单请求 demo

这种拆分保证每个批次都有独立回退点，也能精确判断哪一层引入了回归。

## 25. 与 mini-SGLang 思路的对应关系

参考 mini-SGLang 官方实现：

- Scheduler 负责接收请求、选择 Prefill/Decode batch、调用 Engine、处理完成请求和释放资源：[scheduler.py](https://github.com/sgl-project/mini-sglang/blob/main/python/minisgl/scheduler/scheduler.py)
- Prefill 与 Decode 使用独立 manager：[prefill.py](https://github.com/sgl-project/mini-sglang/blob/main/python/minisgl/scheduler/prefill.py)、[decode.py](https://github.com/sgl-project/mini-sglang/blob/main/python/minisgl/scheduler/decode.py)
- KV 生命周期和 prefix cache 独立于模型算子：[kvcache](https://github.com/sgl-project/mini-sglang/tree/main/python/minisgl/kvcache)
- 官方特性说明包含 chunked prefill、Prefill/Decode 不同 attention backend、Radix Cache 和 overlap scheduling：[features.md](https://github.com/sgl-project/mini-sglang/blob/main/docs/features.md)

第一版只迁移 mini-SGLang 中对 FPGA 真正有价值的四个抽象：

| mini-SGLang 类思路 | FPGA 第一版对应 |
|---|---|
| scheduler owns request state | PS scheduler 拥有 token/layer/stage |
| model runner | qwen_layer_executor + qwen_model_execute_token |
| prefill/decode separation | PREFILL_* 与 DECODE_* 状态 |
| KV lifecycle | fpga_kv_context |

第一版不迁移：

    continuous batching
    radix cache
    paged attention
    distributed workers
    dynamic memory allocator

原因不是这些能力无用，而是当前首先要解决的是控制权仍在 Orin、模块级 TCP 和 KV 数据路径不闭合。

## 26. 第一版完成后的演进

推荐后续顺序：

1. QK direct-cache，删除 KV bridge 热路径。
2. 找回并统一 QK/RoPE 的真实 HLS 源码和 dtype。
3. 实现 T>1 且 causal 正确的 Prefill。
4. 把 Prefill chunk 从逐 token 提升到最多 36 token。
5. 把 attention cache_len 从 64 扩展到 2048。
6. 增加 token 流式读取，避免长生成等待最终响应。
7. 增加固定 KV slot，支持少量多会话。
8. 再引入 paged KV 与 continuous batching。
9. 依据 AXI 计数决定是否把局部热点权重复制到 PL DDR。
10. 最后评估算子融合、双缓冲、DMA/中断和计算访存 overlap。

## 27. 最终执行摘要

最短可行路线是：

    先保护 PS DDR 模型区
      -> SD 一次性加载 + manifest
      -> RoPE 常驻
      -> T=1 完整单层
      -> 24 层 token
      -> token 串行 Prefill
      -> Decode loop
      -> 单 RUN_GENERATE
      -> QK direct-cache

第一版允许性能不理想，但不允许：

    热路径读 SD
    Orin 传权重
    Orin 传中间激活
    Orin 决定每个算子
    PS 与模型区地址重叠
    错误后继续使用半写入 KV

完成这条路线后，系统才从“Orin 远程调用 FPGA 算子”转变为“Orin 提交请求、PS 调度 FPGA 推理”。
