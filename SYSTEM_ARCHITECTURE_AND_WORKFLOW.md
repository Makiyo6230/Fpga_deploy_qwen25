# llme_SDWeight_proj 系统结构与工作流程说明

## 1. 工程目标

当前工程 `D:\FPGA_PRO\llme_SDWeight_proj` 的目标是把 Qwen2.5-0.5B-Instruct 的部分推理算子下沉到 FPGA，同时逐步减少 Orin 与 FPGA 之间的网络传输开销。

系统当前处于三个阶段之间的过渡版本：

1. 模块级 TCP 执行：Orin 每调用一个算子，就通过 TCP 给 PS 发一次请求，PS 调用对应 PL IP，结果再通过 TCP 返回 Orin。
2. SD/DDR 权重路径：权重文件存放在 SD 卡，板端上电后由 PS 读取 SD 卡并加载到 DDR，运行时不再频繁通过网络传大权重。
3. PS 调度型 `RUN_LAYER`：PS 开始把多个算子串成一个层级执行单元，减少模块之间的激活值回传和 TCP 请求次数。

当前已实现的是：

```text
SD 卡权重加载到 DDR
+ 模块级执行
+ 第一阶段 RUN_QWEN_LAYER layer_tail
```

其中 `layer_tail` 已经把每层后半段的多个模块合成一次 TCP 请求，但完整层级执行还没有完全实现。

## 2. 系统组成

### 2.1 Orin 端

Orin 端负责：

1. 加载 HuggingFace 模型配置、tokenizer 和 safetensors 权重。
2. 组织 Qwen2.5 推理流程。
3. 根据 `--fpga-modules` 决定哪些模块走 FPGA。
4. 通过 TCP 协议 `OFQWNRQ1/OFQWNRP1` 与 PS 通信。
5. 收集性能统计并写入 JSON。

主要代码路径：

```text
D:\FPGA_PRO\llme_SDWeight_proj\orin_runtime\qwen2_generate_fpga.py
D:\FPGA_PRO\llme_SDWeight_proj\orin_runtime\fpga_runtime_client.py
D:\FPGA_PRO\llme_SDWeight_proj\orin_runtime\protocol.py
D:\FPGA_PRO\llme_SDWeight_proj\orin_runtime\*_backend.py
```

### 2.2 Zynq PS 端

PS 端负责：

1. 启动 lwIP TCP server。
2. 接收 Orin 的 TCP 请求。
3. 根据 opcode 分发到不同算子。
4. 管理输入/输出 buffer、workspace buffer、weights buffer。
5. 调用 PL 端 HLS IP。
6. 通过 xilffs 读取 SD 卡权重文件。
7. 维护 SD 权重加载状态。

主要代码路径：

```text
D:\FPGA_PRO\llme_SDWeight_proj\llm_sd_workspace\llm_app\src\fpga_tcp_server.c
D:\FPGA_PRO\llme_SDWeight_proj\llm_sd_workspace\llm_app\src\fpga_runtime.c
D:\FPGA_PRO\llme_SDWeight_proj\llm_sd_workspace\llm_app\src\sd_weight_store.c
D:\FPGA_PRO\llme_SDWeight_proj\llm_sd_workspace\llm_app\src\op_*.c
```

### 2.3 PL 端

PL 端包含多个 HLS IP，每个 IP 负责一个算子或一个子模块。

当前使用到的主要模块：

```text
embedding
rmsnorm
qkv_projection
rope
kv_cache_update / gqa_repeat
qk_softmax
attention_out_proj
residual_add
swiglu_mlp
lm_head
```

PL IP 的寄存器基地址由 `ip_registry` 管理。PS 端通过 AXI-Lite 控制 IP，通过 DDR 地址传递输入、权重、输出 buffer。

### 2.4 SD 卡与 DDR

SD 卡用于长期保存模型权重文件。

DDR 用于运行时：

1. 存放从 SD 卡预加载的权重。
2. 存放 TCP 输入激活值。
3. 存放 PL IP 输出激活值。
4. 存放中间 workspace。
5. 存放 KV cache。

当前 SD 权重文件目录通常是：

```text
0:/qwen25_weights/
```

典型文件包括：

```text
shared_embedding_lm_head.fp16.bin
final_norm.weight.bf16.bin
layer00.qkv.wq.bf16.bin
layer00.qkv.wk.bf16.bin
layer00.qkv.wv.bf16.bin
layer00.qkv.bq.bf16.bin
layer00.qkv.bk.bf16.bin
layer00.qkv.bv.bf16.bin
layer00.attn_out.weight.bf16.bin
layer00.input_layernorm.weight.bf16.bin
layer00.post_attention_layernorm.weight.bf16.bin
layer00.mlp.gate.fp16.bin
layer00.mlp.up.fp16.bin
layer00.mlp.down.fp16.bin
...
```

### 2.5 数据来源/去向结构图

下面这张图重点表达 **数据输入来自哪里、输出去哪里**。当前系统里有两条主线：

```text
权重路径：SD 卡 -> PS 读取 -> DDR 预存 -> PL IP 计算时读取
激活路径：Orin -> TCP -> PS/PL 计算 -> TCP -> Orin
```

```mermaid
flowchart LR
    subgraph ORIN["Orin / Python Runtime"]
        TOK["Tokenizer\n输出 input_ids"]
        TORCH["Qwen2.5 调度\nqwen2_generate_fpga.py"]
        ACT_HOST["Host/GPU 激活值\nhidden/Q/K/V/context"]
        PERF["性能 JSON\ntransport/module summary"]
    end

    subgraph NET["TCP 网络 OFQWNRQ1/OFQWNRP1"]
        CTRL["控制字段\nopcode/layer_id/flags"]
        ACT_TX["激活值 payload\nhidden/Q/K/V/context"]
        ACT_RX["结果 payload\nhidden/Q/K/V/context/logits/token"]
    end

    subgraph PS["Zynq PS"]
        LWIP["lwIP TCP Server"]
        DISP["fpga_runtime_dispatch"]
        SDLOAD["sd_weight_store\nxilffs/FatFs"]
        BUF["PS DDR 临时 buffer\nactivation/workspace/output"]
    end

    subgraph SD["外插 SD 卡 FAT32"]
        FILES["qwen25_weights/*.bin\n静态模型权重"]
    end

    subgraph DDR["DDR 预存权重区"]
        SHARED["shared embedding/lm_head\n272269312 bytes"]
        LAYERW["layer00-layer23 固定权重区\n0x50400000 + layer*0x01D00000"]
        FINALW["final_norm\n0x7BC00000"]
        KVCACHE["KV cache / 中间数据区"]
    end

    subgraph PL["PL HLS IP"]
        EMB["Embedding IP"]
        RMS["RMSNorm IP"]
        QKV["QKV Projection IP"]
        ROPE["RoPE IP"]
        KV["KV/GQA IP"]
        QK["QK Softmax IP"]
        LTAIL["RUN_QWEN_LAYER layer_tail\nAttentionOut/Add/RMS/SwiGLU/Add"]
        LM["LM_HEAD IP"]
    end

    TOK -->|"input_ids"| TORCH
    TORCH -->|"opcode/layer/flags"| CTRL
    ACT_HOST -->|"当前模块输入激活值"| ACT_TX
    CTRL --> LWIP
    ACT_TX --> LWIP
    LWIP --> DISP
    DISP -->|"把 TCP 激活值搬到 DDR buffer"| BUF

    FILES -->|"f_open/f_read 分块读取"| SDLOAD
    SDLOAD -->|"shared 权重"| SHARED
    SDLOAD -->|"每层 QKV/AttnOut/RMS/SwiGLU 权重"| LAYERW
    SDLOAD -->|"final norm 权重"| FINALW

    SHARED -->|"embedding/lm_head 计算时读取"| EMB
    SHARED -->|"lm_head 计算时读取"| LM
    LAYERW -->|"RMS/QKV/AttnOut/SwiGLU/layer_tail 计算时读取"| RMS
    LAYERW --> QKV
    LAYERW --> LTAIL
    FINALW -->|"final RMSNorm 计算时读取"| RMS

    BUF -->|"输入激活值"| EMB
    BUF --> RMS
    BUF --> QKV
    BUF --> ROPE
    BUF --> KV
    BUF --> QK
    BUF --> LTAIL
    BUF --> LM

    KV -->|"写入板端 KV cache"| KVCACHE
    KVCACHE -. "后续优化：QK 直接读板端 K/V" .-> QK

    EMB -->|"输出 hidden"| BUF
    RMS -->|"输出 hidden"| BUF
    QKV -->|"输出 Q/K/V"| BUF
    ROPE -->|"输出 rotated Q/K"| BUF
    QK -->|"输出 context/weights"| BUF
    LTAIL -->|"输出 layer hidden"| BUF
    LM -->|"输出 token/logits"| BUF

    BUF -->|"response payload"| ACT_RX
    ACT_RX -->|"回到 Orin，作为下一个模块输入"| ACT_HOST
    TORCH --> PERF
```

当前最关键的结论：

```text
权重多数已经能从 DDR 读取；
但大多数模块的输入激活值仍然来自 Orin TCP payload，
输出激活值也仍然会回到 Orin。
```

## 3. 当前 TCP 协议结构

### 3.1 请求头

Orin 发给 PS 的请求使用固定头：

```text
magic:         OFQWNRQ1
request_id:    uint64
opcode:        uint32
flags:         uint32
payload_bytes: uint32
reserved:      uint32
payload:       bytes
```

### 3.2 响应头

PS 返回：

```text
magic:         OFQWNRP1
request_id:    uint64
status:        uint32
payload_bytes: uint32
avg_hw_time_us:uint32
avg_total_us:  uint32
payload:       bytes
```

注意：响应头中的时间是 PS 侧按 opcode 维护的运行平均值，不是每次调用都额外发送一大段 timing 数组。

### 3.3 SD 权重 flags

当前通过 request flags 表示本次请求是否使用 SD/DDR 权重：

```text
FPGA_REQ_FLAG_USE_SD_WEIGHTS = 0x00000001
layer_id 放在 flags[15:8]
weight_kind 放在 flags[23:16]
```

例如 RMSNorm 有三类权重：

```text
input_layernorm
post_attention_layernorm
final_norm
```

所以 RMSNorm 请求除了 `layer_id`，还需要 `weight_kind`。

## 4. 权重加载流程

### 4.1 上电后的状态

板端程序启动后，TCP server 会起来，但 SD 权重不一定已经加载。

用下面命令检查：

```powershell
python tools\sd_weight_board_debug.py --host 192.168.8.190 --port 50052 status
```

关键字段：

```text
have_xilffs
mounted
shared_loaded
all_preloaded
layer_preloaded_mask
final_norm_preloaded
files_loaded
bytes_loaded
last_path
last_ms
```

含义：

| 字段 | 含义 |
|---|---|
| `have_xilffs` | BSP 是否启用了 xilffs 库 |
| `mounted` | SD FAT 文件系统是否已经挂载成功 |
| `shared_loaded` | embedding/lm_head 共享大权重是否已加载 |
| `all_preloaded` | 24 层和 final norm 是否都已预加载 |
| `layer_preloaded_mask` | 每一层预加载状态，24 层全成功应为 `0xffffff` |
| `final_norm_preloaded` | final RMSNorm 权重是否已加载 |
| `files_loaded` | 已读取文件数量 |
| `bytes_loaded` | 已从 SD 读入 DDR 的总字节数 |
| `last_path` | 最近一次读取的文件路径 |
| `last_ms` | 最近一次读取耗时 |

### 4.2 shared 权重加载

`embedding` 和 `lm_head` 当前共用同一个大权重文件：

```text
shared_embedding_lm_head.fp16.bin
```

原因是 Qwen2.5 通常使用 tied embedding/lm_head weight，也就是：

```text
model.embed_tokens.weight
lm_head.weight
```

可以共用同一份矩阵。

加载命令：

```powershell
python tools\sd_weight_board_debug.py --host 192.168.8.190 --port 50052 load-shared
```

加载成功后：

```text
shared_loaded = 1
bytes_loaded 至少增加 272269312
```

### 4.3 全部权重预加载

推荐调试时先单独执行：

```powershell
python tools\sd_weight_board_debug.py --host 192.168.8.190 --port 50052 --timeout 1800 preload-all
```

这个命令当前由 Orin 端脚本分步执行：

```text
load_shared
preload_layer 0
preload_layer 1
...
preload_layer 23
preload_final
status
```

成功标志：

```text
shared_loaded = 1
all_preloaded = 1
layer_preloaded_mask = 0xffffff
final_norm_preloaded = 1
```

### 4.4 SD 加载路线详解

SD 加载路线要分成两个阶段看：

```text
离线导出阶段：
  HuggingFace safetensors
  -> export_qwen25_fpga_sd_weights.py
  -> qwen25_weights/*.bin
  -> 复制到 FAT32 SD 卡

板端运行阶段：
  Orin 发送 SD_WEIGHT_* 控制命令
  -> PS 通过 xilffs 挂载 SD 卡
  -> PS 用 f_open/f_read 读取 bin 文件
  -> PS 分块 memcpy 到 DDR 固定地址或 shared 缓冲
  -> 后续算子通过 flags 直接使用 DDR 权重地址
```

这里最重要的一点是：

```text
TCP 不传输 1GB 权重。
TCP 只发送“加载 shared / 加载第 N 层 / 加载 final norm”的控制命令。
真正的大数据路径是 SD 卡 -> PS -> DDR。
```

#### 4.4.1 离线导出阶段

导出脚本：

```text
D:\FPGA_PRO\llme_SDWeight_proj\tools\export_qwen25_fpga_sd_weights.py
```

典型命令：

```powershell
python tools\export_qwen25_fpga_sd_weights.py `
  --model-path D:\qwen25 `
  --out-dir E:\qwen25_weights `
  --num-layers 24 `
  --ddr-base 0x40000000 `
  --layer-base 0x50400000 `
  --layer-stride 0x01D00000 `
  --final-norm-addr 0x7BC00000
```

导出脚本会做这些事：

1. 读取本地 Qwen2.5 safetensors。
2. 按 FPGA 需要的 dtype 写成 `.bin`。
3. 按板端代码固定文件名导出。
4. 生成 `manifest.json`，记录文件名、shape、dtype、bytes、DDR 地址、CRC32。
5. 生成 `fpga_sd_weight_manifest_autogen.h`，给后续更完整的权重 registry 使用。

当前权重格式：

| 权重类型 | 文件格式 |
|---|---|
| embedding/lm_head shared | `fp16_le` |
| QKV weight/bias | `bf16_le` |
| attention out weight | `bf16_le` |
| RMSNorm weight | `bf16_le` |
| SwiGLU gate/up/down | `fp16_le` |

SD 卡上推荐目录：

```text
E:\qwen25_weights
```

板端 FatFs 看到的路径通常是：

```text
0:/qwen25_weights/
```

#### 4.4.2 SD 文件系统与目录匹配

当前裸机工程使用 `xilffs`，也就是 FatFs。推荐 SD 分区格式：

```text
FAT32
```

不建议：

```text
exFAT
NTFS
```

板端 `mount_once()` 会尝试这些盘符：

```text
0:/
1:/
2:/
```

挂载成功后还会查找关键文件：

```text
shared_embedding_lm_head.fp16.bin
```

目录候选：

```text
qwen25_weights/
空目录
QWEN25_WEIGHTS/
qwen25/
```

所以最稳的放法是：

```text
0:/qwen25_weights/shared_embedding_lm_head.fp16.bin
0:/qwen25_weights/final_norm.weight.bf16.bin
0:/qwen25_weights/layer00...
...
0:/qwen25_weights/layer23...
```

#### 4.4.3 shared 权重加载路径

shared 文件：

```text
shared_embedding_lm_head.fp16.bin
```

大小：

```text
151936 * 896 * 2 = 272269312 bytes
```

用途：

```text
embedding
lm_head
```

加载函数：

```text
sd_weight_store_load_shared()
```

实际数据流：

```text
SD 文件
  -> f_read 到 workspace scratch，每块最多 4MB
  -> memcpy 到 shared DDR 权重缓冲
  -> fpga_flush_buffer()
  -> shared_loaded = 1
```

为什么 shared 权重不放到 `0x50400000` 分层区域：

```text
embedding 和 lm_head 当前沿用原来的 shared 权重存储/状态管理。
这样能少改现有 embedding/lm_head IP 调用框架。
```

加载成功时 `status` 里应看到：

```text
shared_loaded = 1
last_path = 0:/qwen25_weights/shared_embedding_lm_head.fp16.bin
last_bytes = 272269312
```

#### 4.4.4 每层权重固定 DDR 路径

每层基地址：

```text
layer_base(layer) = 0x50400000 + layer * 0x01D00000
```

每层 stride：

```text
0x01D00000 = 29 MB
```

每层内部偏移：

| 权重 | DDR 地址 |
|---|---|
| QKV WQ | `layer_base + 0x000000` |
| QKV WK | `layer_base + 0x188000` |
| QKV WV | `layer_base + 0x1C0000` |
| QKV BQ | `layer_base + 0x1F8000` |
| QKV BK | `layer_base + 0x1F8700` |
| QKV BV | `layer_base + 0x1F8800` |
| Attention Out | `layer_base + 0x200000` |
| MLP gate | `layer_base + 0x388000` |
| MLP up | `layer_base + 0xBD8000` |
| MLP down | `layer_base + 0x1428000` |
| Input RMSNorm | `layer_base + 0x1C78000` |
| Post RMSNorm | `layer_base + 0x1C78700` |

加载函数：

```text
sd_weight_store_preload_layer(layer_id, scratch)
```

每层会读取 12 个文件：

```text
layerXX.qkv.wq.bf16.bin
layerXX.qkv.wk.bf16.bin
layerXX.qkv.wv.bf16.bin
layerXX.qkv.bq.bf16.bin
layerXX.qkv.bk.bf16.bin
layerXX.qkv.bv.bf16.bin
layerXX.attn_out.weight.bf16.bin
layerXX.mlp.gate.fp16.bin
layerXX.mlp.up.fp16.bin
layerXX.mlp.down.fp16.bin
layerXX.input_layernorm.weight.bf16.bin
layerXX.post_attention_layernorm.weight.bf16.bin
```

每个文件都会检查：

```text
文件存在
文件大小等于 expected_bytes
f_read 返回字节数完整
```

加载成功后：

```text
layer_preloaded_mask |= 1 << layer_id
```

24 层都成功后：

```text
layer_preloaded_mask = 0xffffff
```

#### 4.4.5 final norm 固定 DDR 路径

final norm 文件：

```text
final_norm.weight.bf16.bin
```

固定 DDR 地址：

```text
0x7BC00000
```

加载函数：

```text
sd_weight_store_preload_final()
```

加载成功后：

```text
final_norm_preloaded = 1
```

#### 4.4.6 preload-all 的实际控制流

调试脚本中的 `preload-all` 当前不是让一个 TCP 请求在板端连续读完整 1GB，而是由 host 分步触发：

```text
SD_WEIGHT_LOAD_SHARED
SD_WEIGHT_PRELOAD_LAYER 0
SD_WEIGHT_PRELOAD_LAYER 1
...
SD_WEIGHT_PRELOAD_LAYER 23
SD_WEIGHT_PRELOAD_FINAL
SD_WEIGHT_STATUS
```

这样做是为了避免：

```text
单个 TCP 请求长时间不返回
Windows/Orin 侧误判连接 reset/timeout
lwIP server 长时间无法处理其他请求
```

所以你看到 `preload-all` 跑很久，是因为板端在读 SD 卡；不是网络在传 1GB。

#### 4.4.7 运行时算子如何使用 SD 权重

Orin 推理命令加：

```text
--fpga-use-sd-weights
```

backend 会在 request flags 里设置：

```text
FPGA_REQ_FLAG_USE_SD_WEIGHTS
layer_id
weight_kind
```

PS 端判断：

```text
request_uses_sd_weights(request_flags) == 1
```

然后不再从 TCP payload 里取权重，而是返回 DDR 权重 buffer。

映射关系：

| 算子 | PS 权重入口 | 权重来源 |
|---|---|---|
| RMSNorm | `sd_weight_store_load_rms()` | final 或 layer 固定 DDR |
| QKV Projection | `sd_weight_store_load_qkv()` | layer 固定 DDR |
| Attention Out | `sd_weight_store_load_attention_out()` | layer 固定 DDR |
| SwiGLU MLP | `sd_weight_store_load_swiglu()` | layer 固定 DDR |
| embedding | shared 权重缓冲 | shared DDR buffer |
| lm_head | shared 权重缓冲 | shared DDR buffer |
| layer_tail | 多个 `sd_weight_store_load_*()` | layer 固定 DDR |

如果对应层已经 preload，`sd_weight_store_load_*()` 会直接返回固定 DDR 地址，不再读 SD。

#### 4.4.8 当前计算时使用 DDR 预存权重的模块清单

下面这张表只回答一个问题：**模块计算时，权重到底是不是来自 SD 预加载后的 DDR？**

前提条件：

```text
1. 已经执行 preload-all
2. status 显示 all_preloaded = 1
3. 推理命令使用 --fpga-use-sd-weights
```

| 模块 | 计算时是否使用 DDR 预存权重 | DDR 权重来源 | 输入激活值来源 | 输出去向 | 说明 |
|---|---|---|---|---|---|
| `embedding` | 是 | `shared_embedding_lm_head.fp16.bin` 加载到 shared DDR 缓冲 | Orin 通过 TCP 发送 `token_id` | hidden 回传 Orin | 请求只传 token id，不传 embedding 大权重 |
| `input RMSNorm` | 是 | `layerXX.input_layernorm.weight.bf16.bin` 加载到 layer 固定 DDR 区 | Orin 通过 TCP 发送 hidden | RMSNorm 输出 hidden 回传 Orin | 通过 flags 中 `layer_id + RMS_INPUT` 选择权重 |
| `QKV Projection` | 是 | `layerXX.qkv.*.bf16.bin` 加载到 layer 固定 DDR 区 | Orin 通过 TCP 发送 RMSNorm 后 hidden | Q/K/V 回传 Orin | 不再通过 TCP 发送 WQ/WK/WV/BQ/BK/BV |
| `RoPE` | 否 | 无静态模型权重 | Orin 通过 TCP 发送 Q/K/cos/sin | rotated Q/K 回传 Orin | RoPE 使用位置编码表/输入激活，不读 SD 权重 |
| `KV/GQA` | 否 | 无静态模型权重 | Orin 通过 TCP 发送 K/V | 写板端 KV cache；debug 时 repeated K/V 回传 Orin | 主要状态是 KV cache，不是模型权重 |
| `QK Softmax` | 否 | 无静态模型权重 | 当前仍由 Orin 通过 TCP 发送 Q/K/V | context/attention weights 回传 Orin | 后续要优化成直接读板端 KV cache |
| `Attention Out Projection` | 是 | `layerXX.attn_out.weight.bf16.bin` 加载到 layer 固定 DDR 区 | Orin 通过 TCP 发送 context | attention output hidden 回传 Orin | 如果启用 `layer_tail`，这个模块不再独立 TCP 调用 |
| `Residual Add` | 否 | 无静态模型权重 | Orin 通过 TCP 发送 residual/update | add 输出回传 Orin | 纯激活加法，没有权重 |
| `post_attention RMSNorm` | 是 | `layerXX.post_attention_layernorm.weight.bf16.bin` 加载到 layer 固定 DDR 区 | Orin 通过 TCP 发送 attention add 后 hidden | RMSNorm 输出回传 Orin | 如果启用 `layer_tail`，该阶段在 PS 内部执行 |
| `SwiGLU MLP` | 是 | `layerXX.mlp.gate/up/down.fp16.bin` 加载到 layer 固定 DDR 区 | Orin 通过 TCP 发送 post RMSNorm 后 hidden | MLP 输出回传 Orin | 本次已修复 SD 模式实际未使用固定 DDR 权重地址的问题 |
| `RUN_QWEN_LAYER / layer_tail` | 是 | 内部读取 attention out、post RMSNorm、SwiGLU 的 layer 固定 DDR 权重 | Orin 通过 TCP 发送 `residual hidden + context` | 当前层 output hidden 回传 Orin | 后半层中间激活值留在板端 buffer，不逐模块回传 |
| `final RMSNorm` | 是 | `final_norm.weight.bf16.bin` 加载到 `0x7BC00000` | Orin 通过 TCP 发送最后 hidden | final hidden 回传 Orin | 通过 flags 中 `RMS_FINAL` 选择权重 |
| `LM_HEAD` | 是 | `shared_embedding_lm_head.fp16.bin` 加载到 shared DDR 缓冲 | Orin 通过 TCP 发送 final hidden | selected token/可选 logits 回传 Orin | 和 embedding 共享 tied weight |

可以概括为：

```text
使用 DDR 预存权重：
embedding
input RMSNorm
QKV Projection
Attention Out Projection
post_attention RMSNorm
SwiGLU MLP
RUN_QWEN_LAYER / layer_tail 内部的 AttentionOut/PostRMS/SwiGLU
final RMSNorm
LM_HEAD

不使用 DDR 预存权重：
RoPE
KV/GQA
QK Softmax
Residual Add
```

注意：`不使用 DDR 预存权重` 不等于不使用 DDR。它们仍然可能使用 DDR 存放输入激活、输出激活、workspace 或 KV cache，只是没有静态模型权重需要从 SD 预加载。

#### 4.4.9 SD 状态机

可以把状态理解为：

```text
初始：
  mounted = 0
  shared_loaded = 0
  layer_preloaded_mask = 0
  final_norm_preloaded = 0
  all_preloaded = 0

mount_once：
  f_mount()
  -> f_stat(shared file)
  -> mounted = 1

load-shared：
  f_open(shared)
  -> 分块 f_read
  -> memcpy 到 shared DDR
  -> shared_loaded = 1

preload-layer N：
  读取 layerN 的 12 个文件
  -> memcpy 到 layerN 固定 DDR 区
  -> layer_preloaded_mask bitN = 1

preload-final：
  读取 final_norm
  -> memcpy 到 0x7BC00000
  -> final_norm_preloaded = 1

refresh_all_preloaded：
  shared_loaded == 1
  && final_norm_preloaded == 1
  && layer_preloaded_mask == 0xffffff
  -> all_preloaded = 1
```

#### 4.4.10 常见失败点

| 现象 | 可能原因 |
|---|---|
| `have_xilffs = 0` | BSP 没勾选 xilffs，或当前 app 没链接正确 BSP |
| `mounted = 0` | SD MIO/卡槽不对、SD 未插好、文件系统不是 FAT32 |
| `last_fr = 11` | FatFs 找不到有效路径/盘符/文件，常见于卡槽或目录不匹配 |
| `last_status = 2` | 文件存在但大小和 expected bytes 不一致 |
| `shared_loaded = 0` | shared 文件缺失或读取失败 |
| `layer_preloaded_mask != 0xffffff` | 至少某一层文件缺失、大小不对或读取失败 |
| `all_preloaded = 1` 但输出异常 | dtype、转置、DDR 偏移、算子输入格式可能不匹配 |

#### 4.4.11 SD 路线与性能测试的关系

SD 路线要分开看两个时间：

```text
冷启动初始化：
  SD -> DDR preload

热路径推理：
  DDR 权重已存在
  Orin/PS 只传激活值和控制字段
```

性能对比时建议分两组：

| 测试类型 | 是否包含 SD preload |
|---|---|
| 冷启动性能 | 包含 |
| 热启动性能 | 不包含 |

如果已经执行过 `preload-all` 并确认：

```text
all_preloaded = 1
```

推理命令里建议：

```text
只加 --fpga-use-sd-weights
不加 --fpga-preload-sd-weights
```

### 4.5 为什么不建议每次推理都加 preload

如果每次推理命令都加：

```text
--fpga-preload-sd-weights
```

那么每次推理前都可能检查或触发 SD 加载。即使已经做了跳过逻辑，调试时也容易把加载时间和推理时间混在一起。

建议流程是：

```text
先 preload-all
再运行推理命令
推理命令只加 --fpga-use-sd-weights
```

### 4.6 SD 路线的当前边界

SD 路线只解决权重来源问题：

```text
权重：SD -> DDR
激活值：当前大部分仍是 Orin <-> TCP <-> PS/PL
```

所以 SD 路线本身不会自动消除模块之间的激活值网络传输。要继续提升性能，需要和 `RUN_LAYER`、RoPE 批量化、QK softmax 读板端 KV cache 配合。

## 5. 当前模块数据流

### 5.1 总体路径

当前完整推理的高层路径：

```text
Orin tokenizer
  -> input_ids
  -> embedding
  -> 24 个 decoder layer
  -> final RMSNorm
  -> lm_head
  -> greedy next token
```

如果某个模块在 `--fpga-modules` 中，则调用 FPGA backend；否则使用 PyTorch。

### 5.1.1 当前推理数据流流程图

这张图按一层 decoder 的实际执行顺序画，重点是输入/输出来源：

```mermaid
flowchart TD
    A["Orin tokenizer\ninput text -> input_ids"] --> B["Embedding"]
    W0["DDR shared 权重\nshared_embedding_lm_head.fp16.bin"] --> B
    B -->|"hidden 回传 Orin"| H0["Orin/GPU hidden_states"]

    H0 -->|"hidden TCP payload"| R1["input RMSNorm"]
    W1["DDR layer 权重\ninput_layernorm.weight"] --> R1
    R1 -->|"norm hidden 回传 Orin"| H1["Orin/GPU norm hidden"]

    H1 -->|"norm hidden TCP payload"| QKV["QKV Projection"]
    W2["DDR layer 权重\nWQ/WK/WV/BQ/BK/BV"] --> QKV
    QKV -->|"Q/K/V 回传 Orin"| QKVOUT["Orin/GPU Q/K/V"]

    QKVOUT -->|"Q/K + cos/sin TCP payload"| ROPE["RoPE"]
    ROPE -->|"rotated Q/K 回传 Orin"| RQK["Orin/GPU rotated Q/K + V"]

    RQK -->|"K/V TCP payload"| KV["KV/GQA"]
    KV -->|"写板端 cache"| KVC["板端 KV cache"]
    KV -->|"debug_repeat 时 repeated K/V 回传"| RKVA["Orin/GPU attention K/V"]

    RQK -->|"Q TCP payload"| QK["QK Softmax"]
    RKVA -->|"K/V TCP payload"| QK
    QK -->|"context 回传 Orin"| CTX["Orin/GPU context"]

    H0 -->|"attention residual TCP payload"| LT["RUN_QWEN_LAYER / layer_tail"]
    CTX -->|"context TCP payload"| LT
    W3["DDR layer 权重\nattn_out/post_rms/swiglu"] --> LT
    LT -->|"attention_out/add/post_rms/swiglu/add\n中间激活留在板端"| LT
    LT -->|"layer output hidden 回传 Orin"| HNEXT["Orin/GPU next layer hidden"]

    HNEXT -->|"重复 24 层"| LOOP["下一层 decoder"]
    LOOP --> R1

    HNEXT -->|"最后一层 hidden TCP payload"| RF["final RMSNorm"]
    WF["DDR final_norm 权重"] --> RF
    RF -->|"final hidden 回传 Orin"| HF["Orin/GPU final hidden"]

    HF -->|"final hidden TCP payload"| LM["LM_HEAD"]
    WLM["DDR shared 权重\nshared_embedding_lm_head.fp16.bin"] --> LM
    LM -->|"selected_token / logits 回传 Orin"| OUT["Orin greedy decode\n生成 token"]
```

从这张图可以看到，当前 `layer_tail` 已经让后半层内部的中间激活值留在板端，但 `input RMSNorm -> QKV -> RoPE -> KV/QK` 之间的激活值仍然回到 Orin 再发给下一个模块。

### 5.1.2 SD 预加载流程图

```mermaid
flowchart TD
    M["本地/Orin 模型权重\n*.safetensors"] --> E["export_qwen25_fpga_sd_weights.py"]
    E -->|"按 FPGA dtype/shape 导出"| F["qwen25_weights/*.bin"]
    F -->|"复制到 FAT32 SD 卡"| S["外插 SD 卡\n0:/qwen25_weights/"]

    P0["板端程序启动\nlwIP TCP server"] --> C0["Orin 发送 status/load/preload 控制命令"]
    C0 --> MNT["PS mount_once()\nf_mount + f_stat shared 文件"]
    S --> MNT
    MNT -->|"mounted=1"| LS["load_shared"]
    LS -->|"分块 f_read + memcpy"| D0["DDR shared 权重缓冲\nembedding/lm_head"]

    LS --> L0["preload_layer 0"]
    L0 -->|"12 个 layer00 文件\nf_read + memcpy"| D1["DDR layer00 固定权重区"]
    D1 --> L1["preload_layer 1 ... layer23"]
    L1 -->|"每层 12 个文件"| D2["DDR layer01-layer23 固定权重区"]
    D2 --> FN["preload_final"]
    FN -->|"final_norm.weight.bf16.bin"| D3["DDR final_norm\n0x7BC00000"]

    D0 --> ST["SD_WEIGHT_STATUS"]
    D2 --> ST
    D3 --> ST
    ST -->|"shared_loaded=1\nlayer_preloaded_mask=0xffffff\nfinal_norm_preloaded=1\nall_preloaded=1"| OK["推理热路径可使用\n--fpga-use-sd-weights"]
```

### 5.1.3 目标优化后的数据流

后续完整 `RUN_LAYER` 的目标图应该变成：

```mermaid
flowchart TD
    HIN["Orin 发送当前层 hidden\n+ layer_id/cache_start/position"] --> RL["RUN_LAYER"]
    DDRW["DDR 预存整层权重\nRMS/QKV/AttnOut/SwiGLU"] --> RL
    KVC["板端 KV cache"] --> RL
    RL -->|"板端内部完成\nRMS/QKV/RoPE/KV/QK/AttentionOut/MLP"| HOUT["只回传当前层 output hidden"]
    HOUT -->|"下一层"| HIN
```

最终 `RUN_DECODE_ONE_TOKEN` 的目标是：

```text
Orin 只发送 token_id；
板端完成 embedding + 24 layers + final norm + lm_head；
板端只返回 selected_token。
```

### 5.2 embedding

输入：

```text
token_id
```

权重来源：

```text
SD -> DDR shared_embedding_lm_head.fp16.bin
```

激活值流向：

```text
Orin 发送 token_id
PS/PL 根据 token_id 查表
PS 返回 hidden_states: [1, token_count, 896]
Orin 接收 hidden_states，继续后续层
```

网络传输特点：

```text
请求很小，只传 token_id
响应为 token_count * 896 * 2 bytes
```

### 5.3 input RMSNorm

输入激活：

```text
hidden_states: [1, rows, 896]
```

当前来源：

```text
Orin 通过 TCP 发送
```

权重来源：

```text
SD -> DDR layerXX.input_layernorm.weight.bf16.bin
```

输出：

```text
rmsnorm 后 hidden: [1, rows, 896]
```

当前流向：

```text
PS 返回给 Orin
```

### 5.4 QKV Projection

输入激活：

```text
input RMSNorm 输出 hidden
```

当前来源：

```text
Orin 通过 TCP 发送
```

权重来源：

```text
SD -> DDR
layerXX.qkv.wq.bf16.bin
layerXX.qkv.wk.bf16.bin
layerXX.qkv.wv.bf16.bin
layerXX.qkv.bq.bf16.bin
layerXX.qkv.bk.bf16.bin
layerXX.qkv.bv.bf16.bin
```

输出：

```text
Q: [1, 14, rows, 64]
K: [1, 2, rows, 64]
V: [1, 2, rows, 64]
```

当前流向：

```text
PS 返回 Q/K/V 给 Orin
```

### 5.5 RoPE

输入激活：

```text
Q/K
cos/sin
```

当前来源：

```text
Q/K 来自 Orin 通过 TCP 发送
cos/sin 由 Orin 计算后通过 TCP 发送
```

输出：

```text
旋转后的 Q/K
```

当前流向：

```text
PS 返回 rotated Q/K 给 Orin
```

当前实现的一个重要问题：

```text
RoPE backend 目前按 token 拆分请求。
prefill 有 36 token 时，每层会发 36 次 RoPE 请求。
```

因此如果生成 8 token：

```text
prefill token = 36
decode token = 7
总 RoPE token = 43
RoPE 请求数 = 24 层 * 43 = 1032 次
```

更合理的模块级 RoPE 应该是：

```text
24 层 * 8 次 forward = 192 次
```

完整 `RUN_LAYER` 后，独立 RoPE TCP 请求应减少为：

```text
0 次
```

### 5.6 KV Cache / GQA

输入激活：

```text
rotated K
V
```

当前来源：

```text
Orin 通过 TCP 发送
```

板端动作：

```text
把 K/V 写入板端 KV cache
可选执行 GQA repeat debug
```

当前流向：

```text
debug_repeat 开启时，板端会把 repeated K/V 返回 Orin
Orin 再拿 repeated K/V 做 attention 或验证
```

注意：

```text
debug_repeat 是调试正确性用的。
它会显著增加 response_frame_bytes。
性能测试时应尽快关闭或替换为板端内部消费。
```

### 5.7 QK Softmax

输入激活：

```text
Q
K cache
V cache
```

当前来源：

```text
Orin 通过 TCP 发送 Q/K/V
```

输出：

```text
context: [1, 14, rows, 64]
attention weights
```

当前流向：

```text
context 返回 Orin
attention weights 也返回 Orin
```

当前主要断点：

```text
虽然 KV cache update 已经能在板端写 cache，
但 QK softmax 目前还没有直接从板端 KV cache/DDR 读取 K/V。
```

所以前半层激活值暂时还不能完全留在板端。

### 5.8 RUN_QWEN_LAYER / layer_tail

这是当前新增的第一阶段层级调度入口。

输入激活：

```text
attention residual hidden: [1, rows, 896]
attention context:         [1, rows, 896]
```

当前来源：

```text
Orin 通过 TCP 发送
```

PS 内部执行：

```text
attention_out_proj
-> residual_add
-> post_attention_rmsnorm
-> swiglu_mlp
-> residual_add
```

权重来源：

```text
attention_out_proj: SD -> DDR layerXX.attn_out.weight.bf16.bin
post RMSNorm:       SD -> DDR layerXX.post_attention_layernorm.weight.bf16.bin
SwiGLU gate:        SD -> DDR layerXX.mlp.gate.fp16.bin
SwiGLU up:          SD -> DDR layerXX.mlp.up.fp16.bin
SwiGLU down:        SD -> DDR layerXX.mlp.down.fp16.bin
```

中间激活流向：

```text
全部留在 PS/DDR buffer 内部
不再每个子模块都回传 Orin
```

输出：

```text
当前层输出 hidden: [1, rows, 896]
```

当前流向：

```text
PS 返回给 Orin
```

这一步把原来每层后半段的 5 次 TCP 调用合成 1 次 TCP 调用。

### 5.9 final RMSNorm

输入激活：

```text
最后一层输出 hidden
```

当前来源：

```text
Orin 通过 TCP 发送
```

权重来源：

```text
SD -> DDR final_norm.weight.bf16.bin
```

输出：

```text
final hidden
```

当前流向：

```text
PS 返回给 Orin
```

### 5.10 LM_HEAD

输入激活：

```text
final hidden: [1, 1, 896]
```

当前来源：

```text
Orin 通过 TCP 发送
```

权重来源：

```text
SD -> DDR shared_embedding_lm_head.fp16.bin
```

输出：

```text
selected_token
可选 logits
```

当前流向：

```text
PS 返回 selected_token / logits
Orin 做 token decode
```

性能测试时如果不需要完整 logits，应该避免回传大 logits。

## 6. 当前 8 token 生成时为什么调用这么多次

假设：

```text
模型层数 = 24
max_new_tokens = 8
prefill token = 36
decode 次数 = 7
forward 次数 = 1 次 prefill + 7 次 decode = 8
```

模块级调用数：

| 模块 | 调用次数公式 | 典型次数 |
|---|---:|---:|
| QKV Projection | `24 * 8` | 192 |
| KV/GQA | `24 * 8` | 192 |
| QK Softmax | `24 * 8` | 192 |
| Attention Out | `24 * 8` | 192 |
| SwiGLU MLP | `24 * 8` | 192 |
| Residual Add | `24 * 8 * 2` | 384 |
| RMSNorm | `24 * 8 * 2 + 8 final_norm` | 392 |
| RoPE 当前实现 | `24 * (36 + 7)` | 1032 |

如果启用当前 `layer_tail`：

| 模块 | 变化 |
|---|---|
| Attention Out | 独立 TCP 调用应降为 0 |
| SwiGLU MLP | 独立 TCP 调用应降为 0 |
| Residual Add | 独立 TCP 调用应降为 0 |
| Post RMSNorm | 后半层中的 post RMSNorm 不再独立 TCP 调用 |
| RUN_QWEN_LAYER / layer_tail | 新增 `24 * 8 = 192` 次 |

这不是最终目标，但可以明显减少后半层 TCP 往返和中间激活回传。

## 7. 当前瓶颈分析

### 7.1 最大瓶颈：模块级 TCP 往返过多

SD 权重预加载解决的是：

```text
权重不再每次通过网络发送
```

但没有完全解决：

```text
激活值仍然在 Orin 和 FPGA 之间来回传
```

当前大量路径仍是：

```text
Orin 激活值 -> TCP -> PS/PL
PS/PL 输出 -> TCP -> Orin
Orin 再作为下个模块输入 -> TCP -> PS/PL
```

这会导致：

1. TCP request/response 次数非常多。
2. 小包开销被放大。
3. Orin CPU 侧序列化/反序列化开销增加。
4. PS 侧 lwIP 收发和 memcpy 开销增加。
5. PL IP 计算时间被网络和调度时间淹没。

### 7.2 RoPE 当前按 token 拆分

当前 RoPE 是最明显的请求数放大点。

例如 prefill 36 token：

```text
每层 RoPE 请求 = 36 次
24 层 = 864 次
```

这对 TCP 性能很不友好。

短期优化：

```text
把 RoPE 改成 token_count <= 36 的批量请求
```

目标：

```text
1032 次 -> 192 次
```

更进一步：

```text
RoPE 变成 RUN_LAYER 内部阶段，独立 TCP 请求 -> 0 次
```

### 7.3 QK Softmax 仍通过 TCP 接收 K/V

当前前半层无法完全留在板端的核心原因是：

```text
KV cache update 能写板端 cache
但 QK softmax 仍要求 Orin 把 K/V 作为 TCP payload 传回来
```

这会造成数据路径绕远：

```text
PL 写 KV cache
-> Orin 仍拿到 K/V 或 repeated K/V
-> Orin 再通过 TCP 传给 QK softmax
```

正确的后续方向应该是：

```text
QK softmax 直接从板端 KV cache/DDR 读取历史 K/V
```

这样 Q/K/V 才能真正留在板端流转。

### 7.4 debug_repeat 增加网络负担

`KV/GQA debug_repeat` 会让板端把 repeated K/V 返回 Orin。

这个功能适合正确性验证，但不适合最终性能测试。

如果 JSON 里看到：

```text
fpga_kv_gqa_debug_repeat = true
response_frame_bytes 很大
```

说明性能数据里混入了大量调试回传。

优化方向：

```text
调通正确性后关闭 debug_repeat
或者让 QK softmax 直接消费板端 repeated/cache 数据
```

### 7.5 SD 卡加载时间不应计入推理热路径

SD 卡读取约 1GB 权重本身可能需要几十秒。

这部分应作为初始化成本：

```text
上电后 preload-all 一次
后续多次推理复用 DDR 权重
```

不要把它和每次生成 token 的性能混在一起比较。

### 7.6 PS 端 memcpy 和格式转换

当前 PS 端仍会做：

```text
TCP payload -> activation buffer memcpy
PL output buffer -> response payload memcpy
SwiGLU fp32 output -> bf16 转换
```

这些开销短期可以接受，但层级执行越深入，越应该减少不必要的数据搬移。

## 8. 当前推荐调试流程

### 8.1 下载新 ELF

Vitis 使用：

```text
D:\FPGA_PRO\llme_SDWeight_proj\llm_sd_workspace\llm_app\Debug\llm_app.elf
```

### 8.2 网络检查

```powershell
ping 192.168.8.190
```

### 8.3 SD 权重状态

```powershell
cd D:\FPGA_PRO\llme_SDWeight_proj
python tools\sd_weight_board_debug.py --host 192.168.8.190 --port 50052 status
```

### 8.4 预加载全部权重

```powershell
python tools\sd_weight_board_debug.py --host 192.168.8.190 --port 50052 --timeout 1800 preload-all
```

成功后确认：

```powershell
python tools\sd_weight_board_debug.py --host 192.168.8.190 --port 50052 status
```

### 8.5 单模块检查

```powershell
python tools\sd_weight_board_debug.py --host 192.168.8.190 --port 50052 rmsnorm --layer 0 --rows 1 --rms-kind input
python tools\sd_weight_board_debug.py --host 192.168.8.190 --port 50052 qkv --layer 0 --rows 1
python tools\sd_weight_board_debug.py --host 192.168.8.190 --port 50052 attention-out --layer 0 --rows 1
python tools\sd_weight_board_debug.py --host 192.168.8.190 --port 50052 swiglu --layer 0 --rows 1
```

### 8.6 layer_tail 检查

```powershell
python tools\sd_weight_board_debug.py --host 192.168.8.190 --port 50052 --timeout 600 layer-tail --layer 0 --rows 1
```

成功标志：

```text
status = OK
stage_mask = 0x0000001f
```

### 8.7 layer_tail 联跑

在 Orin 上：

```bash
python -m orin_runtime.qwen2_generate_fpga \
  --model-path /home/nvidia/models/Qwen2.5-0.5B-Instruct \
  --device cuda:0 \
  --dtype float16 \
  --fpga-host 192.168.8.190 \
  --fpga-port 50052 \
  --fpga-modules embedding,rmsnorm,kv_gqa,lm_head,qkv_projection,rope,qk_softmax,layer_tail \
  --fpga-use-sd-weights \
  --prefill-chunk-size 36 \
  --fpga-ping \
  --fpga-timeout 600 \
  --max-new-tokens 1 \
  --output-json results_layer_tail_1tok.json
```

不要同时写：

```text
attention_out_proj,residual_add,swiglu_mlp
```

因为它们已经被 `layer_tail` 覆盖。

## 9. 性能 JSON 怎么看

### 9.1 总体指标

| 字段 | 含义 |
|---|---|
| `load_seconds` | Orin 从本地磁盘加载模型权重到内存/GPU 的时间 |
| `generate_seconds` | 实际生成阶段耗时，包括 prefill 和 decode |
| `tokens_per_second` | `generated_token_count / generate_seconds` |
| `fpga_sd_preload_seconds` | 如果本次命令触发了 SD preload，这里是 SD preload 用时 |

### 9.2 transport 指标

每个 backend 的 `transport.total` 里常见字段：

| 字段 | 含义 |
|---|---|
| `request_count` | TCP 请求次数 |
| `request_frame_bytes` | 请求方向累计字节数 |
| `response_frame_bytes` | 响应方向累计字节数 |
| `total_wire_bytes` | 请求+响应总线字节数 |
| `wall_time_ms` | Orin 侧观察到的总耗时 |
| `avg_hw_time_us` | PS 侧统计的平均硬件/内部执行时间 |
| `avg_board_total_time_us` | PS 侧统计的平均请求处理总时间 |
| `avg_board_non_hw_overhead_us` | PS 总时间减去 hw 时间，近似 PS 调度/搬移/协议开销 |
| `effective_wire_mbps` | 按总字节和 wall time 粗算的有效吞吐 |

### 9.3 layer_tail 指标

重点看：

```text
fpga_layer_tail_summary.calls
fpga_layer_tail_summary.last_stage_mask
fpga_layer_tail_summary.transport.total.request_count
fpga_layer_tail_summary.transport.total.avg_hw_time_ms
fpga_layer_tail_summary.transport.total.avg_board_total_time_ms
```

正常情况下：

```text
last_stage_mask = 0x0000001f
calls = 24 * forward 次数
```

如果生成 8 token 且 prefill 1 次、decode 7 次：

```text
calls = 24 * 8 = 192
```

## 10. 后续优化方案

### 10.1 第一优先级：RoPE 批量化

当前 RoPE 按 token 拆请求，prefill 阶段开销非常大。

短期改法：

```text
请求一次传 token_count <= 36 的 Q/K/cos/sin
PL 一次处理整块 token
响应一次返回整块 rotated Q/K
```

收益：

```text
RoPE 请求数从 1032 降到 192
```

风险：

```text
需要确认 PL RoPE IP 是否支持 token_count > 1
如果 IP 支持，主要改 PS wrapper 和 Orin backend
如果 IP 不支持，需要改 HLS
```

### 10.2 第二优先级：QK softmax 直接读取板端 KV cache

这是完整 `RUN_LAYER` 的关键。

目标路径：

```text
QKV 输出 K/V
-> RoPE 后 K 写入板端 KV cache
-> QK softmax 直接从板端 KV cache 读 K/V
```

Orin 不再接收和重传 K/V。

需要改：

1. KV cache 的 DDR 地址布局文档化。
2. `op_qk_softmax` 支持从 cache base + layer_id + cache_start/cache_len 读取 K/V。
3. TCP `RUN_LAYER` 请求增加 `cache_start/cache_end/position_start`。
4. 关闭或弱化 `debug_repeat`。

### 10.3 第三优先级：完整 PS 调度型 RUN_LAYER

目标：

```text
Orin -> PS:
  layer_id
  hidden_states
  position_start
  cache_start
  cache_end

PS/PL 内部:
  input_rmsnorm
  qkv_projection
  rope
  kv_cache_update
  qk_softmax
  attention_out_proj
  residual_add
  post_rmsnorm
  swiglu_mlp
  residual_add

PS -> Orin:
  layer output hidden
```

收益：

```text
每层从多个 TCP 请求降为 1 个 TCP 请求
中间激活值大部分留在板端
```

### 10.4 第四优先级：RUN_PREFILL_BLOCK

如果完整 `RUN_LAYER` 正确后，可以继续把 prefill 的多层循环也下沉。

目标：

```text
Orin 发送一段 input hidden/token
PS 连续执行 24 层
PS 返回最后 hidden 或 logits
```

收益：

```text
24 层 * 多模块 TCP
降为
prefill chunk 级 TCP
```

难点：

```text
PS 需要管理每层输入输出 ping-pong buffer
KV cache 地址必须稳定
错误定位会更难
```

### 10.5 第五优先级：RUN_DECODE_ONE_TOKEN

decode 阶段每次只处理 1 个 token，适合最终做成：

```text
Orin 发送 token_id
PS 完成 embedding + 24 layers + final norm + lm_head
PS 返回 selected_token
```

收益最大：

```text
每生成 1 token 只需 1 次 TCP 请求
```

这是最终减少网络开销的方向。

## 11. 推荐演进路线

建议不要一步跳到全模型下沉，而是按下面顺序验证：

```text
阶段 0：SD preload 全部权重稳定，status 正确
阶段 1：单模块 SD 权重正确性验证
阶段 2：layer_tail 正确性验证
阶段 3：layer_tail 参与 1 token 联跑，输出 token 与旧路线对齐
阶段 4：layer_tail 参与 1-8 token 性能测试
阶段 5：RoPE 批量化
阶段 6：QK softmax 读取板端 KV cache
阶段 7：完整 RUN_LAYER
阶段 8：RUN_PREFILL_BLOCK / RUN_DECODE_ONE_TOKEN
```

每完成一个阶段，都保存：

```text
输出 JSON
命令行
生成 token
关键 transport 统计
板端 status
```

这样后续定位性能回退时，不会把 SD 加载、网络传输、PL 计算、PS 调度混在一起。

## 12. 当前结论

当前工程已经把权重来源从网络传输逐步改为 SD/DDR，但激活值还没有完全留在板端。

因此现在的主要瓶颈不是“权重从哪里来”，而是：

```text
模块级 TCP 调用过多
激活值反复跨 Orin/FPGA 网络边界
RoPE 按 token 拆分
QK softmax 仍依赖 TCP 输入 K/V
debug_repeat 回传过多调试数据
```

`layer_tail` 是向完整层级执行迈出的第一步。它已经把每层后半段的中间激活值留在板端，但要获得更明显的性能提升，下一步必须把前半层尤其是 `QK softmax` 的 K/V 输入来源改成板端 KV cache。
