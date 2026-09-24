# Qwen2.5 FPGA 全量权重 SD 卡启动加载方案

本文档说明如何把当前工程从“Orin 通过 TCP 反复上传模型权重”改造成“所有静态模型权重存入 SD 卡，开发板上电后 PS 一次性加载到 DDR，推理时 TCP 只传控制信息、输入 token、activation、中间结果和输出”。

目标不是最小验证版本，而是最大程度减少网络通信开销的完整路径。

目标工程：

- PS/Vitis 工程：`D:\FPGA_PRO\llmv1_proj\llme3_workspace\llm_app`
- PS/Vitis 实际代码：`llm_sd_workspace/llm_app/src`
- Orin runtime：`orin_runtime`
- 当前模型：`Qwen2.5-0.5B-Instruct`

## 1. 最终目标

最终运行链路：

```text
SD 卡 FAT32 分区
  -> PS 启动 mount SD
  -> 读取全部静态权重 bin
  -> 写入预留 DDR 权重区
  -> flush cache
  -> 建立 weight registry
  -> 启动 TCP server
  -> Orin 只发送 RUN 请求和动态数据
  -> PS dispatch 根据 opcode/layer/kind 从 DDR 权重区取权重
  -> PL IP 计算
  -> PS 返回动态输出
```

要从网络中移除的静态权重：

| 模块 | 需要 SD 化的静态权重 |
|---|---|
| embedding | `model.embed_tokens.weight` |
| lm_head | 当前工程和 embedding 共用 `model.embed_tokens.weight` |
| rmsnorm | 每层 `input_layernorm.weight`、`post_attention_layernorm.weight`、最终 `model.norm.weight` |
| qkv_projection | 每层 `q_proj.weight/bias`、`k_proj.weight/bias`、`v_proj.weight/bias` |
| attention_out_proj | 每层 `o_proj.weight` |
| swiglu_mlp | 每层 `gate_proj.weight`、`up_proj.weight`、`down_proj.weight` |

不需要 SD 权重的模块：

| 模块 | 原因 |
|---|---|
| kv_gqa / kv_cache_update | KV cache 是运行时动态状态，不是静态模型权重 |
| rope | cos/sin 和 position 相关，不是模型权重；可以运行时传输、板端计算或板端缓存 |
| qk_softmax | 没有静态模型权重 |
| residual_add | 没有静态模型权重 |

重要边界：

- 当前算子运行框架和 TCP 协议主体不改。
- 不扩大正常 response header。
- 不把全部权重编译成 C 静态数组，避免 `.bss` 巨大。
- 全部静态权重进入 SD 卡和 DDR 预留权重区。
- 推理热路径不读 SD，SD 只在上电启动或显式 reload 时读取。
- TCP 上传权重路径可以保留为调试 fallback，但正常性能测试必须强制使用 SD 权重。

## 2. 当前工程通信现状

当前推理链路：

```text
Orin Python
  -> TCP OFQWNRQ1 request
  -> PS/lwIP server
  -> fpga_runtime_dispatch()
  -> op_*_run()
  -> PL IP
  -> TCP OFQWNRP1 response
```

当前 request header 已有 `flags` 字段：

```c
typedef struct __attribute__((packed)) {
    uint8_t magic[8];
    uint64_t request_id;
    uint32_t opcode;
    uint32_t flags;
    uint32_t payload_bytes;
    uint32_t reserved0;
} fpga_request_header_t;
```

`flags` 用来传递轻量控制信息，例如：

- 当前层号 `layer_id`
- 是否使用 SD/DDR 权重
- RMSNorm 类型：input/post/final

当前 response header 固定 32 字节：

```c
typedef struct __attribute__((packed)) {
    uint8_t magic[8];
    uint64_t request_id;
    uint32_t status;
    uint32_t payload_bytes;
    uint32_t hw_time_us;
    uint32_t total_time_us;
} fpga_response_header_t;
```

后续不要为了权重状态和统计继续扩大每次 response。权重加载状态、平均耗时、错误计数应在板端保存，必要时通过 query 类小请求读取。

## 3. 当前模型参数和全量权重大小

当前模型参数：

| 参数 | 数值 |
|---|---:|
| hidden_size | 896 |
| vocab_size | 151936 |
| intermediate_size | 4864 |
| q_heads | 14 |
| kv_heads | 2 |
| head_dim | 64 |
| max_rows | 36 |
| num_layers | 24 |

权重尺寸按当前 wire dtype 计算：

| 权重 | dtype | 每份字节数 | 说明 |
|---|---|---:|---|
| `model.embed_tokens.weight` | fp16 | 272,269,312 | 当前 embedding 和 lm_head 共用 |
| `q_proj.weight` | bf16 | 1,605,632 | 每层 |
| `k_proj.weight` | bf16 | 229,376 | 每层 |
| `v_proj.weight` | bf16 | 229,376 | 每层 |
| `q_proj.bias` | bf16 | 1,792 | 每层，无 bias 时导出全 0 |
| `k_proj.bias` | bf16 | 256 | 每层，无 bias 时导出全 0 |
| `v_proj.bias` | bf16 | 256 | 每层，无 bias 时导出全 0 |
| `o_proj.weight` | bf16 | 1,605,632 | 每层 |
| `mlp.gate_proj.weight` | fp16 | 8,716,288 | 每层 |
| `mlp.up_proj.weight` | fp16 | 8,716,288 | 每层 |
| `mlp.down_proj.weight` | fp16 | 8,716,288 | 每层 |
| `input_layernorm.weight` | bf16 | 1,792 | 每层 |
| `post_attention_layernorm.weight` | bf16 | 1,792 | 每层 |
| `model.norm.weight` | bf16 | 1,792 | 最终 norm |

24 层估算：

| 项目 | 字节数 |
|---|---:|
| 每层 QKV + O + MLP + 两个 RMSNorm | 29,824,768 |
| 24 层合计 | 715,794,432 |
| shared embedding/lm_head | 272,269,312 |
| final norm | 1,792 |
| tied embedding 总计 | 988,065,536 |
| 如果 lm_head 不和 embedding 共享，额外增加 | 272,269,312 |

结论：

- 当前 Qwen2.5-0.5B tied embedding 方案需要约 0.99 GB DDR 权重区。
- 如果后续模型不 tie embedding/lm_head，则需要约 1.26 GB DDR 权重区。
- SD 卡建议至少准备 8 GB，FAT32/exFAT 取决于 BSP 支持；Vitis xilffs 常用 FAT32。
- DDR 地址规划必须避开程序 `.text/.data/.bss/heap/stack`、activation/workspace、KV cache 和 PL 其它 buffer。

## 4. SD 卡文件组织

SD 卡目录：

```text
0:/qwen25_weights/
  manifest.json
  SHA256SUMS.txt
  fpga_sd_weight_manifest_autogen.h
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
  layer23.qkv.wq.bf16.bin
  layer23.qkv.wk.bf16.bin
  layer23.qkv.wv.bf16.bin
  layer23.qkv.bq.bf16.bin
  layer23.qkv.bk.bf16.bin
  layer23.qkv.bv.bf16.bin
  layer23.attn_out.weight.bf16.bin
  layer23.mlp.gate.fp16.bin
  layer23.mlp.up.fp16.bin
  layer23.mlp.down.fp16.bin
  layer23.input_layernorm.weight.bf16.bin
  layer23.post_attention_layernorm.weight.bf16.bin
  final_norm.weight.bf16.bin
```

PS 端不要解析 JSON。推荐同时生成两个文件：

- `manifest.json`：给人、Orin、PC 脚本审计。
- `fpga_sd_weight_manifest_autogen.h`：给 PS 工程编译，里面是固定 C 表。

示例 `manifest.json`：

```json
{
  "format": "qwen25_fpga_sd_weights_v1",
  "model": "Qwen2.5-0.5B-Instruct",
  "hidden_size": 896,
  "vocab_size": 151936,
  "intermediate_size": 4864,
  "num_layers": 24,
  "embedding_lm_head_tied": true,
  "entries": [
    {
      "id": "shared_embedding_lm_head",
      "file": "shared_embedding_lm_head.fp16.bin",
      "dtype": "fp16_le",
      "shape": [151936, 896],
      "bytes": 272269312,
      "ddr_addr": "0x40000000",
      "crc32": "0x00000000"
    },
    {
      "id": "layer00.qkv.wq",
      "file": "layer00.qkv.wq.bf16.bin",
      "dtype": "bf16_le",
      "shape": [896, 896],
      "bytes": 1605632,
      "ddr_addr": "0x50400000",
      "crc32": "0x00000000"
    }
  ]
}
```

示例自动生成 C 表：

```c
typedef enum {
    FPGA_WEIGHT_SHARED_EMBED_LMHEAD = 0,
    FPGA_WEIGHT_LAYER_QKV_WQ,
    FPGA_WEIGHT_LAYER_QKV_WK,
    FPGA_WEIGHT_LAYER_QKV_WV,
    FPGA_WEIGHT_LAYER_QKV_BQ,
    FPGA_WEIGHT_LAYER_QKV_BK,
    FPGA_WEIGHT_LAYER_QKV_BV,
    FPGA_WEIGHT_LAYER_ATTN_OUT,
    FPGA_WEIGHT_LAYER_MLP_GATE,
    FPGA_WEIGHT_LAYER_MLP_UP,
    FPGA_WEIGHT_LAYER_MLP_DOWN,
    FPGA_WEIGHT_LAYER_RMS_IN,
    FPGA_WEIGHT_LAYER_RMS_POST,
    FPGA_WEIGHT_FINAL_NORM
} fpga_weight_kind_t;

typedef struct {
    fpga_weight_kind_t kind;
    uint32_t layer_id;      /* 0..23, or 0xFFFFFFFF for shared/final */
    const char *path;       /* "0:/qwen25_weights/..." */
    uint64_t ddr_addr;
    uint32_t bytes;
    uint32_t crc32;
} fpga_sd_weight_entry_t;
```

## 5. DDR 地址规划

当前工程已有：

- `KV_GQA_PL_DDR_K_BASEADDR = 0x00000000`
- `KV_GQA_PL_DDR_V_BASEADDR = 0x00C00000`
- PS runtime 里有 activation/workspace/output/static weight buffer

因此不要把全量权重放在低地址。建议在 Vivado Address Editor、linker script 和 PS runtime 中明确预留一段高地址 DDR 作为权重区。

如果板卡是 2 GB DDR，可按下面模板规划：

```text
权重 DDR reserve:
  base = 0x40000000
  end  = 0x7BD00000
  size = 0x3BD00000
```

示例布局：

| 区域 | DDR 地址 | 大小 |
|---|---:|---:|
| shared embedding/lm_head | 0x40000000 | 0x103A8000 |
| layer weight base | 0x50400000 | 24 * 0x01D00000 |
| final norm | 0x7BC00000 | 0x700 |

每层 stride：

```c
#define FPGA_LAYER_WEIGHT_STRIDE 0x01D00000ULL
```

每层内部偏移：

| 权重 | offset | size |
|---|---:|---:|
| q_proj.weight | 0x000000 | 0x188000 |
| k_proj.weight | 0x188000 | 0x038000 |
| v_proj.weight | 0x1C0000 | 0x038000 |
| q_proj.bias | 0x1F8000 | 0x000700 |
| k_proj.bias | 0x1F8700 | 0x000100 |
| v_proj.bias | 0x1F8800 | 0x000100 |
| o_proj.weight | 0x200000 | 0x188000 |
| mlp.gate_proj.weight | 0x388000 | 0x850000 |
| mlp.up_proj.weight | 0xBD8000 | 0x850000 |
| mlp.down_proj.weight | 0x1428000 | 0x850000 |
| input_layernorm.weight | 0x1C78000 | 0x000700 |
| post_attention_layernorm.weight | 0x1C78700 | 0x000700 |

地址计算：

```c
#define FPGA_WEIGHT_DDR_BASE              0x40000000ULL
#define FPGA_SHARED_EMBED_LMHEAD_ADDR     0x40000000ULL
#define FPGA_LAYER_WEIGHT_BASE            0x50400000ULL
#define FPGA_LAYER_WEIGHT_STRIDE          0x01D00000ULL
#define FPGA_FINAL_NORM_ADDR              0x7BC00000ULL

#define FPGA_LAYER_ADDR(layer, offset) \
    (FPGA_LAYER_WEIGHT_BASE + ((uint64_t)(layer) * FPGA_LAYER_WEIGHT_STRIDE) + (offset))
```

落地前必须确认：

- `lscript.ld` 没有把程序、heap、stack 放进权重区。
- activation/workspace/output buffer 不和权重区重叠。
- KV cache 区不和权重区重叠。
- PL IP 的 m_axi 能访问这段 DDR。
- IP 地址寄存器如果只有 32 bit，地址必须小于 4 GB。
- 每个权重起始地址至少 64 字节对齐，大文件建议 4 KB 对齐。

## 6. Orin 端导出全量权重

新增脚本：

```text
tools/export_qwen25_fpga_sd_weights.py
```

命令示例：

```bash
python tools/export_qwen25_fpga_sd_weights.py \
  --model-path /home/nvidia/models/Qwen2.5-0.5B-Instruct \
  --out-dir /media/nvidia/SDCARD/qwen25_weights \
  --num-layers 24 \
  --ddr-base 0x40000000 \
  --layer-base 0x50400000 \
  --layer-stride 0x01D00000 \
  --final-norm-addr 0x7BC00000
```

导出规则：

| HF key | 输出文件 | dtype |
|---|---|---|
| `model.embed_tokens.weight` | `shared_embedding_lm_head.fp16.bin` | fp16_le |
| `model.layers.{i}.self_attn.q_proj.weight` | `layerXX.qkv.wq.bf16.bin` | bf16_le |
| `model.layers.{i}.self_attn.k_proj.weight` | `layerXX.qkv.wk.bf16.bin` | bf16_le |
| `model.layers.{i}.self_attn.v_proj.weight` | `layerXX.qkv.wv.bf16.bin` | bf16_le |
| `model.layers.{i}.self_attn.q_proj.bias` | `layerXX.qkv.bq.bf16.bin` | bf16_le or zero |
| `model.layers.{i}.self_attn.k_proj.bias` | `layerXX.qkv.bk.bf16.bin` | bf16_le or zero |
| `model.layers.{i}.self_attn.v_proj.bias` | `layerXX.qkv.bv.bf16.bin` | bf16_le or zero |
| `model.layers.{i}.self_attn.o_proj.weight` | `layerXX.attn_out.weight.bf16.bin` | bf16_le |
| `model.layers.{i}.mlp.gate_proj.weight` | `layerXX.mlp.gate.fp16.bin` | fp16_le |
| `model.layers.{i}.mlp.up_proj.weight` | `layerXX.mlp.up.fp16.bin` | fp16_le |
| `model.layers.{i}.mlp.down_proj.weight` | `layerXX.mlp.down.fp16.bin` | fp16_le |
| `model.layers.{i}.input_layernorm.weight` | `layerXX.input_layernorm.weight.bf16.bin` | bf16_le |
| `model.layers.{i}.post_attention_layernorm.weight` | `layerXX.post_attention_layernorm.weight.bf16.bin` | bf16_le |
| `model.norm.weight` | `final_norm.weight.bf16.bin` | bf16_le |

导出脚本要保持和当前 TCP 路径相同的 tensor layout。PyTorch `F.linear(x, weight)` 的 `weight` shape 是 `[out_features, in_features]`，当前 TCP 路径按这个布局发送，SD 导出也必须保持相同布局，不要转置。

核心转换函数：

```python
from pathlib import Path
import json
import zlib
import torch
from safetensors.torch import load_file

def tensor_to_fp16_le_bytes(t: torch.Tensor) -> bytes:
    arr = t.detach().cpu().contiguous().to(torch.float16).numpy()
    return arr.astype("<f2", copy=False).tobytes()

def tensor_to_bf16_le_bytes(t: torch.Tensor) -> bytes:
    words = t.detach().cpu().contiguous().to(torch.bfloat16).view(torch.uint16).numpy()
    return words.astype("<u2", copy=False).tobytes()

def write_entry(path: Path, payload: bytes) -> int:
    path.write_bytes(payload)
    return zlib.crc32(payload) & 0xFFFFFFFF
```

如果模型是多 shard safetensors：

- 读取 `model.safetensors.index.json`
- 根据 `weight_map` 找到每个 tensor 所在 shard
- 按需加载 shard，避免一次性占用过多 Orin 内存

导出后检查：

```bash
find /media/nvidia/SDCARD/qwen25_weights -type f -name "*.bin" -printf "%f %s\n" | sort
sha256sum /media/nvidia/SDCARD/qwen25_weights/*.bin > /media/nvidia/SDCARD/qwen25_weights/SHA256SUMS.txt
sync
```

关键 size 检查：

```text
shared_embedding_lm_head.fp16.bin = 272269312
layerXX.mlp.gate.fp16.bin         = 8716288
layerXX.mlp.up.fp16.bin           = 8716288
layerXX.mlp.down.fp16.bin         = 8716288
layerXX.qkv.wq.bf16.bin           = 1605632
layerXX.qkv.wk.bf16.bin           = 229376
layerXX.qkv.wv.bf16.bin           = 229376
layerXX.attn_out.weight.bf16.bin  = 1605632
layerXX.input_layernorm.weight    = 1792
layerXX.post_attention_layernorm  = 1792
final_norm.weight.bf16.bin        = 1792
```

## 7. Vitis BSP 启用 SD/FATFS

在 Vitis 里做：

1. 打开 platform BSP settings。
2. standalone domain 启用 `xilffs`。
3. 确认 XSA 里包含 SD/eMMC 外设，通常是 `psu_sd_0` 或 `psu_sd_1`。
4. 重新 build platform/BSP。
5. app 源码 include：

```c
#include "ff.h"
```

如果命令行 build 时出现 `f_mount/f_open/f_read undefined`，说明当前 app 链接的 BSP 没有启用 FatFS，需要重新生成 BSP 并确认 include/lib 路径指向新 BSP。

## 8. PS 端新增模块

新增文件：

```text
ps_runtime/include/fpga_sd_weights.h
ps_runtime/src/fpga_sd_weights.c
ps_runtime/include/fpga_weight_registry.h
ps_runtime/src/fpga_weight_registry.c
ps_runtime/include/fpga_sd_weight_manifest_autogen.h
```

`fpga_weight_registry` 是 PS 端权重地址表。所有算子 dispatch 都通过它按 `(kind, layer_id)` 取 DDR 地址。

### 8.1 fpga_weight_registry.h

```c
#ifndef FPGA_WEIGHT_REGISTRY_H_
#define FPGA_WEIGHT_REGISTRY_H_

#include <stdint.h>
#include "fpga_buffers.h"
#include "fpga_status.h"

#define FPGA_WEIGHT_LAYER_NONE 0xFFFFFFFFU

typedef enum {
    FPGA_WEIGHT_SHARED_EMBED_LMHEAD = 0,
    FPGA_WEIGHT_LAYER_QKV_WQ,
    FPGA_WEIGHT_LAYER_QKV_WK,
    FPGA_WEIGHT_LAYER_QKV_WV,
    FPGA_WEIGHT_LAYER_QKV_BQ,
    FPGA_WEIGHT_LAYER_QKV_BK,
    FPGA_WEIGHT_LAYER_QKV_BV,
    FPGA_WEIGHT_LAYER_ATTN_OUT,
    FPGA_WEIGHT_LAYER_MLP_GATE,
    FPGA_WEIGHT_LAYER_MLP_UP,
    FPGA_WEIGHT_LAYER_MLP_DOWN,
    FPGA_WEIGHT_LAYER_RMS_IN,
    FPGA_WEIGHT_LAYER_RMS_POST,
    FPGA_WEIGHT_FINAL_NORM
} fpga_weight_kind_t;

fpga_status_t fpga_weight_registry_set(
    fpga_weight_kind_t kind,
    uint32_t layer_id,
    void *addr,
    uint32_t bytes);

int fpga_weight_registry_get(
    fpga_weight_kind_t kind,
    uint32_t layer_id,
    fpga_buffer_t *buffer);

void fpga_weight_registry_clear(void);
void fpga_weight_registry_print_summary(void);

#endif
```

### 8.2 fpga_sd_weights.h

```c
#ifndef FPGA_SD_WEIGHTS_H_
#define FPGA_SD_WEIGHTS_H_

#include "fpga_runtime.h"
#include "fpga_status.h"

fpga_status_t fpga_sd_weights_load_all(fpga_runtime_t *runtime);
void fpga_sd_weights_print_summary(void);

#endif
```

### 8.3 fpga_sd_weights.c 核心流程

```c
#include "fpga_sd_weights.h"

#include <string.h>
#include "ff.h"
#include "xil_cache.h"
#include "xil_printf.h"
#include "fpga_sd_weight_manifest_autogen.h"
#include "fpga_weight_registry.h"
#include "op_lm_head.h"

static FATFS g_fs;

static fpga_status_t read_file_to_ddr(const char *path, UINTPTR dst, uint32_t expected_bytes)
{
    FIL file;
    FRESULT rc;
    UINT br;
    uint32_t remaining = expected_bytes;
    UINTPTR cursor = dst;
    static uint8_t chunk[64 * 1024] __attribute__((aligned(64)));

    rc = f_open(&file, path, FA_READ);
    if (rc != FR_OK) {
        xil_printf("[SD] open failed %s rc=%d\r\n", path, rc);
        return FPGA_STATUS_ERROR;
    }

    while (remaining != 0U) {
        UINT want = remaining > sizeof(chunk) ? sizeof(chunk) : remaining;
        rc = f_read(&file, chunk, want, &br);
        if (rc != FR_OK || br == 0U) {
            xil_printf("[SD] read failed %s rc=%d br=%u remain=%lu\r\n",
                       path, rc, br, (unsigned long)remaining);
            f_close(&file);
            return FPGA_STATUS_ERROR;
        }
        memcpy((void *)cursor, chunk, br);
        Xil_DCacheFlushRange(cursor, br);
        cursor += br;
        remaining -= br;
    }

    f_close(&file);
    return FPGA_STATUS_OK;
}

fpga_status_t fpga_sd_weights_load_all(fpga_runtime_t *runtime)
{
    FRESULT rc;
    (void)runtime;

    fpga_weight_registry_clear();

    rc = f_mount(&g_fs, "0:/", 1);
    if (rc != FR_OK) {
        xil_printf("[SD] mount failed rc=%d\r\n", rc);
        return FPGA_STATUS_ERROR;
    }
    xil_printf("[SD] mount ok\r\n");

    for (uint32_t i = 0; i < FPGA_SD_WEIGHT_ENTRY_COUNT; ++i) {
        const fpga_sd_weight_entry_t *e = &g_fpga_sd_weight_entries[i];
        fpga_status_t status;

        xil_printf("[SD] load %s -> 0x%08lx bytes=%lu\r\n",
                   e->path, (unsigned long)e->ddr_addr, (unsigned long)e->bytes);

        status = read_file_to_ddr(e->path, (UINTPTR)e->ddr_addr, e->bytes);
        if (status != FPGA_STATUS_OK) {
            return status;
        }

        status = fpga_weight_registry_set(e->kind, e->layer_id,
                                          (void *)(UINTPTR)e->ddr_addr, e->bytes);
        if (status != FPGA_STATUS_OK) {
            return status;
        }
    }

    op_lm_head_bind_weight_storage(
        (void *)(UINTPTR)FPGA_SHARED_EMBED_LMHEAD_ADDR,
        LM_HEAD_WEIGHT_BYTES,
        LM_HEAD_HIDDEN_SIZE,
        LM_HEAD_VOCAB_SIZE);

    xil_printf("[SD] all weights ready\r\n");
    return FPGA_STATUS_OK;
}
```

## 9. main.c 启动顺序

推荐启动顺序：

```text
init_platform()
fpga_runtime_init()
fpga_sd_weights_load_all()
init_network()
start_tcp_server()
main loop
```

理由：

- TCP server 启动时，Orin query 到的权重状态已经是 ready。
- 网络性能测试不会包含 SD 读卡时间。
- SD 加载失败能在串口直接暴露，避免 Orin 侧误以为只是网络异常。

`main.c` 示例：

```c
#include "fpga_sd_weights.h"

...

status = fpga_runtime_init(&runtime);
if (status != FPGA_STATUS_OK) {
    xil_printf("runtime init failed\r\n");
    return -1;
}

status = fpga_sd_weights_load_all(&runtime);
if (status != FPGA_STATUS_OK) {
    xil_printf("[SD] full weight load failed, stop TCP server\r\n");
    return -1;
}

fpga_sd_weights_print_summary();

status = fpga_tcp_server_start(&runtime);
```

如果你要做性能基准，建议 SD 权重加载失败时直接退出，不要静默 fallback 到 TCP 上传。否则测试结果里可能混入巨大权重传输。

## 10. lm_head 和 embedding 接入

当前工程现状：

- `op_lm_head.c` 有静态 `lm_head_weight_storage[LM_HEAD_WEIGHT_BYTES]`。
- `op_embedding.c` 通过 `op_lm_head_weight_storage_addr()` 使用同一份权重。
- Orin 当前 lm_head 调用使用 `weights["model.embed_tokens.weight"]`，也就是 tied embedding。

需要改成可绑定外部 DDR 权重地址。

### 10.1 op_lm_head.h 新增接口

```c
fpga_status_t op_lm_head_bind_weight_storage(
    void *addr,
    uint64_t bytes,
    uint32_t hidden_size,
    uint32_t vocab_size);
```

### 10.2 op_lm_head.c 修改

新增动态权重指针：

```c
static uint8_t lm_head_weight_storage[LM_HEAD_WEIGHT_BYTES] FPGA_ALIGNED(FPGA_BUFFER_ALIGNMENT);
static uint8_t *g_lm_head_weight_base = lm_head_weight_storage;
static uint64_t g_lm_head_weight_capacity = LM_HEAD_WEIGHT_BYTES;
```

把所有直接使用 `lm_head_weight_storage` 的运行路径改成使用 `g_lm_head_weight_base`。

```c
void *op_lm_head_weight_storage_addr(void)
{
    return g_lm_head_weight_base;
}
```

绑定函数：

```c
fpga_status_t op_lm_head_bind_weight_storage(
    void *addr,
    uint64_t bytes,
    uint32_t hidden_size,
    uint32_t vocab_size)
{
    if (addr == 0 ||
        bytes < LM_HEAD_WEIGHT_BYTES ||
        hidden_size != LM_HEAD_HIDDEN_SIZE ||
        vocab_size != LM_HEAD_VOCAB_SIZE) {
        return FPGA_STATUS_BAD_REQUEST;
    }

    g_lm_head_weight_base = (uint8_t *)addr;
    g_lm_head_weight_capacity = bytes;
    g_weight_state.ready = 1U;
    g_weight_state.upload_active = 0U;
    g_weight_state.total_bytes = LM_HEAD_WEIGHT_BYTES;
    g_weight_state.next_offset = LM_HEAD_WEIGHT_BYTES;
    g_weight_state.hidden_size = hidden_size;
    g_weight_state.vocab_size = vocab_size;
    Xil_DCacheFlushRange((UINTPTR)g_lm_head_weight_base, LM_HEAD_WEIGHT_BYTES);
    return FPGA_STATUS_OK;
}
```

运行时：

- `RUN_EMBEDDING` request 只传 token ids。
- `RUN_LM_HEAD` request 不再传 272 MB 权重。
- PL IP 使用 `0x40000000` 处的 shared embedding/lm_head 权重。

## 11. SwiGLU MLP 接入

`RUN_SWIGLU_MLP` payload 已经包含 `layer_id`，因此 SD 化时不需要扩大协议。

目标逻辑：

```text
如果 request gate/up/down bytes 都为 0：
    从 fpga_weight_registry 按 layer_id 获取 gate/up/down DDR 地址
    如果 registry 没有该层权重，返回 BAD_REQUEST
否则：
    可保留现有 TCP 上传权重路径作为 debug
```

PS dispatch 伪代码：

```c
if (weights_are_empty) {
    if (!fpga_weight_registry_get(FPGA_WEIGHT_LAYER_MLP_GATE, layer_id, &gate_buffer) ||
        !fpga_weight_registry_get(FPGA_WEIGHT_LAYER_MLP_UP, layer_id, &up_buffer) ||
        !fpga_weight_registry_get(FPGA_WEIGHT_LAYER_MLP_DOWN, layer_id, &down_buffer)) {
        return FPGA_STATUS_BAD_REQUEST;
    }
    params.gate_weight = gate_buffer;
    params.up_weight = up_buffer;
    params.down_weight = down_buffer;
} else {
    /* debug fallback: existing TCP payload weight path */
}
```

Orin 端：

- 增加 `--fpga-weight-source sd`。
- SD 模式下 `FpgaSwiGLUMLPBackend` 发送空 gate/up/down weight payload。
- 保留 `layer_id` 字段。

热路径网络变化：

```text
之前：hidden input + gate/up/down weights + output
之后：hidden input + output
```

每层每次调用可减少约 26.15 MB 请求数据。

## 12. QKV Projection 接入

当前 QKV request 通常包含：

```text
x + wq + wk + wv + bq + bk + bv
```

SD 模式目标：

```text
x only
flags = layer_id | FPGA_REQ_FLAG_WEIGHT_SOURCE_SD
```

建议 flags 定义：

```c
#define FPGA_REQ_FLAG_LAYER_ID_MASK       0x000000FFU
#define FPGA_REQ_FLAG_WEIGHT_SOURCE_SD    0x00000100U
```

PS dispatch：

```c
if ((request_header->flags & FPGA_REQ_FLAG_WEIGHT_SOURCE_SD) != 0U) {
    uint32_t layer_id = request_header->flags & FPGA_REQ_FLAG_LAYER_ID_MASK;

    if (!fpga_weight_registry_get(FPGA_WEIGHT_LAYER_QKV_WQ, layer_id, &wq_buffer) ||
        !fpga_weight_registry_get(FPGA_WEIGHT_LAYER_QKV_WK, layer_id, &wk_buffer) ||
        !fpga_weight_registry_get(FPGA_WEIGHT_LAYER_QKV_WV, layer_id, &wv_buffer) ||
        !fpga_weight_registry_get(FPGA_WEIGHT_LAYER_QKV_BQ, layer_id, &bq_buffer) ||
        !fpga_weight_registry_get(FPGA_WEIGHT_LAYER_QKV_BK, layer_id, &bk_buffer) ||
        !fpga_weight_registry_get(FPGA_WEIGHT_LAYER_QKV_BV, layer_id, &bv_buffer)) {
        return FPGA_STATUS_BAD_REQUEST;
    }
} else {
    /* debug fallback: existing TCP payload weight path */
}
```

Orin 端：

- `FpgaRuntimeClient.run_qkv_projection_raw(payload, flags=0)` 透出 flags。
- `project_qkv()` 调用链传入 `layer_idx`。
- SD 模式下 QKV payload 只打包 hidden input，不打包 wq/wk/wv/bias。

热路径网络变化：

```text
之前：hidden input + wq/wk/wv/bq/bk/bv + q/k/v output
之后：hidden input + q/k/v output
```

每层每次调用可减少约 2.30 MB 请求数据。

## 13. Attention Out Projection 接入

当前 request：

```text
x + o_proj.weight
```

SD 模式目标：

```text
x only
flags = layer_id | FPGA_REQ_FLAG_WEIGHT_SOURCE_SD
```

PS dispatch：

```c
if ((request_header->flags & FPGA_REQ_FLAG_WEIGHT_SOURCE_SD) != 0U) {
    uint32_t layer_id = request_header->flags & FPGA_REQ_FLAG_LAYER_ID_MASK;

    if (!fpga_weight_registry_get(FPGA_WEIGHT_LAYER_ATTN_OUT, layer_id, &weight_buffer)) {
        return FPGA_STATUS_BAD_REQUEST;
    }
} else {
    /* debug fallback: existing TCP payload weight path */
}
```

Orin 端：

- `run_attention_out_proj_raw(payload, flags=0)` 透出 flags。
- attention out 调用链传入 `layer_idx`。
- SD 模式下 payload 只打包 context/input activation，不打包 `o_proj.weight`。

每层每次调用可减少约 1.61 MB 请求数据。

## 14. RMSNorm 接入

RMSNorm 权重虽然很小，但为了达到“所有能用的权重都在 SD 卡”的目标，也要 SD 化。

每层有两个 RMSNorm：

- `input_layernorm.weight`
- `post_attention_layernorm.weight`

最后还有：

- `model.norm.weight`

建议 flags 编码：

```c
#define FPGA_REQ_FLAG_LAYER_ID_MASK       0x000000FFU
#define FPGA_REQ_FLAG_WEIGHT_SOURCE_SD    0x00000100U
#define FPGA_REQ_FLAG_RMS_KIND_MASK       0x00000600U
#define FPGA_REQ_FLAG_RMS_INPUT           0x00000000U
#define FPGA_REQ_FLAG_RMS_POST            0x00000200U
#define FPGA_REQ_FLAG_RMS_FINAL           0x00000400U
```

SD 模式目标：

```text
input activation only
flags = layer_id | FPGA_REQ_FLAG_WEIGHT_SOURCE_SD | RMS kind
```

PS dispatch：

```c
if ((request_header->flags & FPGA_REQ_FLAG_WEIGHT_SOURCE_SD) != 0U) {
    uint32_t layer_id = request_header->flags & FPGA_REQ_FLAG_LAYER_ID_MASK;
    uint32_t rms_kind = request_header->flags & FPGA_REQ_FLAG_RMS_KIND_MASK;
    fpga_weight_kind_t kind;

    if (rms_kind == FPGA_REQ_FLAG_RMS_FINAL) {
        kind = FPGA_WEIGHT_FINAL_NORM;
        layer_id = FPGA_WEIGHT_LAYER_NONE;
    } else if (rms_kind == FPGA_REQ_FLAG_RMS_POST) {
        kind = FPGA_WEIGHT_LAYER_RMS_POST;
    } else {
        kind = FPGA_WEIGHT_LAYER_RMS_IN;
    }

    if (!fpga_weight_registry_get(kind, layer_id, &weight_buffer)) {
        return FPGA_STATUS_BAD_REQUEST;
    }
} else {
    /* debug fallback: existing TCP payload weight path */
}
```

每次 RMSNorm 可减少 1,792 字节。单次收益不大，但 24 层多次调用会让统计更干净，并且避免“还有权重走网络”的例外。

## 15. Orin runtime 参数和行为

新增参数：

```bash
--fpga-weight-source tcp|sd
```

建议性能测试时使用：

```bash
--fpga-weight-source sd
```

语义：

| 值 | 行为 |
|---|---|
| `sd` | 强制使用板端 SD/DDR 权重；如果板端未 ready，直接报错 |
| `tcp` | 强制使用现有 TCP 上传权重路径，仅用于对照和 debug |

不建议性能测试默认使用 `auto`，因为 `auto` 可能在 SD 加载失败时悄悄 fallback 到 TCP，导致网络开销异常变大。

Orin 启动前应 query board：

```python
if args.fpga_weight_source == "sd":
    state = client.query_weight_status()
    if not state.all_static_weights_ready:
        raise RuntimeError("FPGA SD weights are not ready")
```

各模块 SD 模式下：

| 模块 | Orin request payload |
|---|---|
| embedding | token ids |
| rmsnorm | input activation |
| qkv_projection | input activation |
| rope | q/k 和 position/cos/sin 动态数据 |
| kv_gqa | 当前 token 的 k/v 动态数据 |
| qk_softmax | q/k/cache/score 所需动态数据 |
| attention_out_proj | attention context/input activation |
| residual_add | 两路 activation |
| swiglu_mlp | input activation |
| lm_head | hidden activation |

## 16. PS 权重状态查询

建议新增轻量 query opcode 或复用已有 query status，让 Orin 能确认：

```json
{
  "sd_weights_loaded": true,
  "num_layers": 24,
  "shared_embedding_lm_head": true,
  "qkv_layers_ready": 24,
  "attention_out_layers_ready": 24,
  "mlp_layers_ready": 24,
  "rms_input_layers_ready": 24,
  "rms_post_layers_ready": 24,
  "final_norm_ready": true,
  "total_weight_bytes": 988065536
}
```

这个 query 不在每次算子调用里发送，只在程序启动或测试开始前发送一次。

## 17. Cache 一致性要求

PS 从 SD 读到 DDR 后，必须 flush：

```c
Xil_DCacheFlushRange((UINTPTR)addr, bytes);
```

PL IP 写 output 后，PS 读之前必须 invalidate：

```c
Xil_DCacheInvalidateRange((UINTPTR)addr, bytes);
```

当前 `fpga_flush_buffer()` 和 `fpga_invalidate_buffer()` 已经封装了普通 buffer。SD 固定 DDR 地址也要遵守同样规则。

建议读取方式：

- FatFS `f_read()` 先读到 64 KB 对齐 chunk。
- `memcpy()` 到最终 DDR 权重地址。
- 每 chunk 或每文件 flush。
- 不建议直接把 `f_read()` 目标设成高地址 DDR，除非确认 SD 驱动、cache、alignment、地址映射都稳定。

## 18. CRC 和版本校验

每个权重 entry 保存：

```text
bytes
crc32
dtype
shape
model_id
```

PS 启动时至少校验：

- 文件是否存在
- 读取字节数是否等于 expected bytes
- CRC32 是否一致

启动日志建议：

```text
[SD] manifest model=Qwen2.5-0.5B-Instruct hidden=896 vocab=151936 layers=24
[SD] load shared_embedding_lm_head.fp16.bin bytes=272269312 crc=ok
[SD] load layer00.qkv.wq.bf16.bin bytes=1605632 crc=ok
...
[SD] load final_norm.weight.bf16.bin bytes=1792 crc=ok
[SD] all weights ready total=988065536
```

CRC 不匹配时：

```text
[SD] CRC mismatch file=... expected=0x... got=0x...
[SD] full weight load failed
```

性能测试版本建议直接停止启动 TCP server，避免误测。

## 19. 全量实施清单

1. 在 Orin 端新增 `tools/export_qwen25_fpga_sd_weights.py`，导出全部静态权重 bin、`manifest.json`、`fpga_sd_weight_manifest_autogen.h`。
2. 确认 SD 卡目录为 `0:/qwen25_weights/`，文件名和 autogen header 完全一致。
3. 在 Vivado/Vitis 地址规划中预留 DDR 权重区，确认不和程序、heap、stack、activation、workspace、KV cache 重叠。
4. BSP 启用 `xilffs`，重新 build platform/BSP。
5. PS 端新增 `fpga_sd_weights.c/h`，负责 mount SD、读取所有文件、flush cache、注册权重。
6. PS 端新增 `fpga_weight_registry.c/h`，按 `(kind, layer_id)` 保存 DDR 权重地址和大小。
7. 修改 `main.c`，在 `fpga_runtime_init()` 后、网络启动前调用 `fpga_sd_weights_load_all()`。
8. 修改 `op_lm_head.c/h`，支持绑定 shared embedding/lm_head DDR 地址。
9. 确认 `op_embedding.c` 继续通过 `op_lm_head_weight_storage_addr()` 使用同一份 shared 权重。
10. 修改 `dispatch_swiglu_mlp()`，当 gate/up/down weight bytes 为 0 时，从 registry 按 layer_id 取 MLP 权重。
11. 修改 QKV dispatch，SD 模式下通过 request header `flags` 获取 layer_id，从 registry 取 wq/wk/wv/bq/bk/bv。
12. 修改 attention out dispatch，SD 模式下通过 `flags` 获取 layer_id，从 registry 取 o_proj.weight。
13. 修改 RMSNorm dispatch，SD 模式下通过 `flags` 获取 layer_id 和 RMS kind，从 registry 取对应 norm weight。
14. 修改 Orin `FpgaRuntimeClient`，让 qkv、attention_out、rmsnorm raw request 都能传 flags。
15. 修改 Orin 模块调用链，让 qkv、attention_out、rmsnorm 都能拿到当前 layer_idx/kind。
16. 新增 `--fpga-weight-source sd`，SD 模式强制不上传静态权重，板端没 ready 就报错。
17. 跑单模块测试，确认所有涉及静态权重的 request bytes 不再包含 weight bytes。
18. 跑多模块 1 到 8 token 测试，保存 JSON，比较 token、吞吐、wire bytes、board time。

## 20. 回归测试矩阵

| 测试 | 命令重点 | 通过标准 |
|---|---|---|
| 板端启动 | 串口日志 | `[SD] all weights ready` 后启动 TCP server |
| ping | `--fpga-ping` | TCP 正常 |
| weight status | `--fpga-weight-source sd` | Orin 确认全部静态权重 ready |
| embedding 单模块 | `--fpga-modules embedding` | request 只含 token ids |
| rmsnorm 单模块 | `--fpga-modules rmsnorm` | request 不含 norm weight |
| qkv 单模块 | `--fpga-modules qkv_projection` | request 不含 q/k/v weights 和 bias |
| attention out 单模块 | `--fpga-modules attention_out_proj` | request 不含 o_proj.weight |
| swiglu 单模块 | `--fpga-modules swiglu_mlp` | request 不含 gate/up/down weights |
| lm_head 单模块 | `--fpga-modules lm_head` | request 不含 272 MB lm_head weight |
| 多模块 1 token | `--max-new-tokens 1` | token 和 TCP 权重版本一致 |
| 多模块 8 token | `--max-new-tokens 8` | 不死锁，输出合理，wire bytes 显著下降 |

测试命令示例：

```bash
python -m orin_runtime.qwen2_generate_fpga \
  --model-path /home/nvidia/models/Qwen2.5-0.5B-Instruct \
  --device cuda:0 \
  --dtype float16 \
  --fpga-host 192.168.8.190 \
  --fpga-port 50052 \
  --fpga-modules embedding,rmsnorm,kv_gqa,lm_head,qkv_projection,rope,qk_softmax,attention_out_proj,residual_add,swiglu_mlp \
  --fpga-weight-source sd \
  --fpga-swiglu-mlp-layers all \
  --fpga-swiglu-mlp-max-rows 36 \
  --prefill-chunk-size 36 \
  --fpga-ping \
  --fpga-timeout 600 \
  --max-new-tokens 8 \
  --output-json sd_full_weights_8tok.json
```

性能观察字段：

```text
transport.total.wall_time_ms
transport.total.board_total_time_ms
transport.total.hw_time_ms
transport.total.board_non_hw_overhead_ms
transport.total.estimated_host_network_overhead_ms
transport.total.request_frame_bytes
transport.total.response_frame_bytes
transport.total.effective_wire_mbps
transport.by_opcode.<RUN_*>().request_frame_bytes
transport.by_opcode.<RUN_*>().response_frame_bytes
transport.by_opcode.<RUN_*>().total_wire_bytes
generate_seconds
tokens_per_second
```

预期现象：

- `load_seconds` 不再包含 Orin 上传大权重的时间。
- 所有单模块权重上传字节为 0。
- `request_frame_bytes` 大幅下降，尤其是 `lm_head`、`embedding`、`swiglu_mlp`。
- `board_total_time_ms` 不应包含 SD 读卡时间，因为 SD 加载发生在 TCP server 启动前。

## 21. 最终热路径网络开销目标

全量 SD 权重后，每个模块热路径仍然需要传动态数据：

| 模块 | 还需要走网络的数据 | 已移除的数据 |
|---|---|---|
| embedding | token ids、hidden output | embedding table |
| rmsnorm | input activation、output activation | RMSNorm weight |
| qkv_projection | input activation、q/k/v output | q/k/v weights 和 bias |
| rope | q/k、position/cos/sin、rope 后 q/k | 无静态权重 |
| kv_gqa | 当前 k/v、cache 相关动态数据 | 无静态权重 |
| qk_softmax | q、k/cache、score/value 动态数据 | 无静态权重 |
| attention_out_proj | attention context、output activation | o_proj.weight |
| residual_add | 两路 activation、output activation | 无静态权重 |
| swiglu_mlp | input activation、output activation | gate/up/down weights |
| lm_head | hidden activation、logits/top-k/token 输出 | lm_head/embedding weight |

这条路径能消除静态权重的网络传输，但仍然保留当前“Orin 按模块通过 TCP 调度 FPGA”的架构，所以 activation 和中间结果仍然会走网络。

如果后续还要继续降低网络开销，下一步不是继续搬权重，而是改变调度粒度：

- 把多个算子融合成 board-side layer/block 执行。
- Orin 只发送 token ids、position、少量控制信息。
- PS/PL 在板端完成一层或多层内部的数据流转。
- TCP 只返回最终 hidden/logits/token。

这会改变算子运行框架和 TCP 协议，不属于本文档当前目标。

## 22. 常见问题

### 22.1 SD mount failed

检查：

- BSP 是否启用 `xilffs`。
- SD 卡是否 FAT32。
- 路径是否用 `0:/qwen25_weights/...`。
- FSBL 是否正确初始化 SD 控制器。
- 板卡实际使用的是 `psu_sd_0` 还是 `psu_sd_1`。

### 22.2 Orin 仍然上传权重

检查：

- 是否设置 `--fpga-weight-source sd`。
- PS weight status 是否显示 `all_static_weights_ready=true`。
- Orin raw request 是否仍在打包 weight tensor。
- qkv/attention_out/rmsnorm raw wrapper 是否把 flags 传到底层 `pack_request()`。
- 是否运行的是新 ELF。

### 22.3 结果 token 不一致

检查：

- dtype 是否一致：embedding/lm_head/swiglu 用 fp16，qkv/o/rms 用 bf16。
- tensor layout 是否和 TCP 路径一致，没有误转置。
- QKV bias 在原模型不存在时是否导出全 0。
- `layer_id` 是否正确传递。
- RMS kind 是否正确区分 input/post/final。
- DDR 地址是否对齐，cache 是否 flush。
- PL IP 读到的地址是否和 registry 中地址一致。

### 22.4 PL IP timeout

检查：

- IP 是否能访问权重 DDR 地址范围。
- Vivado Address Editor 是否把 HP/HPC 端口映射到同一 DDR。
- IP 地址寄存器是否需要 64-bit 地址。
- 权重区是否和 KV cache/output/workspace 重叠。
- cache flush 是否遗漏。

### 22.5 启动很慢

这是正常现象。全量读取约 0.99 GB 权重，启动时间取决于 SD 卡速度、FatFS chunk 大小和 DDR memcpy 速度。

优化方向：

- 使用高速 SD 卡。
- 增大 read chunk，比如 256 KB 或 1 MB。
- 减少串口逐文件打印。
- 只在 debug 版本做 CRC，性能版本只校验 bytes。
- 如果硬件支持，可评估 eMMC、QSPI、NVMe 或通过 PL DMA 加载。

## 23. 当前方案收益边界

全量 SD 权重方案解决的是“静态权重重复经 TCP 传输”的问题。它最大化减少当前架构下的权重通信开销。

它不能消除：

- 每个模块输入 activation 的网络传输。
- 每个模块输出 activation 的网络传输。
- KV cache、rope、softmax 等动态数据传输。
- Orin 按模块调度造成的多次 request/response 往返。

因此，完成本文档方案后，性能瓶颈可能从“权重上传”转移到：

- TCP 往返次数
- activation 传输量
- PS/lwIP 拷贝开销
- PL 算子实际计算时间

这时再评估是否需要 layer/block 级协议或板端融合执行。
