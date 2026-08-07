# 05 RoPE 模块

对应框架入口：`op_rope.*` / `FPGA_OP_RUN_ROPE`。

当前工程使用 `D:\master\yan\LLM\qwen25_jxp\qwen25_rope` 重新导出的 BF16 版本：

```text
ip_repo/qwen25_rope_bf16/  Exported Vivado HLS IP
```

HLS top：

```c
void qwen25_rope_bf16(
    const bf16_t *q_proj,
    const bf16_t *k_proj,
    const bf16_t *rope_cos,
    const bf16_t *rope_sin,
    bf16_t *q_states,
    bf16_t *k_states,
    int B,
    int T);
```

接口风格：

```text
control: s_axi_control / ap_ctrl_hs
data:    m_axi_gmem0..m_axi_gmem5
dtype:   bf16_le
B/T:     AXI-Lite scalar registers
```

当前 Vivado 工程集成地址：

```text
cell: qwen25_rope_bf16_0
control base: 0xA0040000
```

支持形状：

```text
B = 1
T = 1..36
A = 14
K = 2
D = 64
```

数据格式：

```text
q_proj input:  [B, T, A * 64], bf16_le
k_proj input:  [B, T, K * 64], bf16_le
rope_cos input:[B, T, 64], bf16_le
rope_sin input:[B, T, 64], bf16_le
q_states out:  [B, A, T, 64], bf16_le
k_states out:  [B, K, T, 64], bf16_le
```

注意：

- 旧 `m5_rope_D64` 是 FP16，且 `B/T/A/K` 为裸 PL 输入，需要额外 GPIO 控制 `ap_start`。当前版本已改为 BF16 和标准 AXI-Lite 控制。
- Runtime 不再使用 RoPE GPIO 启动，直接写 `AP_CTRL` 并轮询 `ap_done`。
