# 08 Attention QK Softmax + Value 模块

对应框架入口：`op_qk_softmax.*` / `FPGA_OP_RUN_QK_SOFTMAX`。

当前工程使用 `D:\master\yan\LLM\qwen25_jxp\qwen25_attn` 的统一 BF16 版本。它把原先的 `attn_prefill` 和 `attn_decode` 合并为一个 HLS top，通过 `T`、`CL`、`causal` 区分运行模式。

```text
ip_repo/qwen25_attn_bf16/  Exported Vivado HLS IP
```

HLS top：

```c
void qwen25_attn_bf16(
    const bf16_t *in_q,
    const bf16_t *in_k,
    const bf16_t *in_v,
    bf16_t *attn_output,
    bf16_t *attn_weights,
    int B,
    int T,
    int CL,
    int causal,
    const bf16_t *pl_k_cache,
    const bf16_t *pl_v_cache,
    int layer_id,
    int cache_stride,
    int use_pl_kv);
```

接口风格：

```text
control: s_axi_control / ap_ctrl_hs
data:    m_axi_gmem0..m_axi_gmem6
dtype:   bf16_le
B/T/CL/causal/layer_id/cache_stride/use_pl_kv: AXI-Lite scalar registers
```

当前 Vivado 工程集成地址：

```text
cell: qwen25_attn_bf16_0
control base: 0xA0050000
```

支持形状：

```text
B = 1
T = 1..36
CL = 1..2048
A = 14
K = 2
G = 7
D = 64
PL KV cache stride = 2048
```

运行模式：

```text
prefill: T=36, CL=36, causal=1
decode:  T=1,  CL<=64, causal=0
```

数据格式：

```text
in_q input:       [B, A, T, 64], bf16_le
in_k input:       [B, K, CL, 64], bf16_le
in_v input:       [B, K, CL, 64], bf16_le
pl_k_cache input: [24, K, 2048, 64], bf16_le
pl_v_cache input: [24, K, 2048, 64], bf16_le
attn_weights out: [B, A, T, CL], bf16_le
attn_output out:  [B, T, A, 64], bf16_le
```

注意：

- 原来拆成 `attn_prefill` 和 `attn_decode` 是为了分别优化长序列 causal prefill 和单 token decode，两者 mask、循环边界和性能目标不同。
- 当前已按工程统一性改成一个 IP；PL KV 版本 csynth 能通过，但在 10ns 目标、2.7ns uncertainty 下估算 Fmax 约 `119.31 MHz`，后续 bitstream 若时序不收敛，需要继续优化 unified HLS 或降低该核时钟目标。
- Runtime 会按 `query_len > 1 && query_len == key_len` 设置 `causal=1`，其它情况使用 decode/window 模式 `causal=0`。
- `use_pl_kv=0` 保留旧 compact K/V 路径；`use_pl_kv=1` 时 QK Attention 从 PL DDR cache 直接读取 `[layer][kv_head][token][dim]`，PS 不再需要为 QK 整理完整 compact K/V。
- `llm_app` 当前默认 `FPGA_QK_ATTENTION_USE_PL_KV_DIRECT=1`，必须和带 `gmem5/gmem6` 的新版 QK IP bitstream 一起使用；旧 bitstream 回退测试时需要把该宏设为 `0` 重新编译。
- `CL=2048` 路径目前是先接通功能的直接扩展，csynth 估算最坏延迟约 `205209717` cycles，后续性能优化应改成 tiled/streaming attention，避免一次性缓存完整 K/V 和 weights。
