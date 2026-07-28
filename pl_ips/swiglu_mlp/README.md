# swiglu_mlp

Qwen2.5-0.5B 模块 13 的固定 36-row tile HLS IP。

```text
gate = x @ W_gate^T
up   = x @ W_up^T
mid  = silu(gate) * up
out  = mid @ W_down^T
```

## 接口

```text
top: swiglu_mlp
s_axi_control
m_axi_gmem0: x(fp16) / out(fp32)
m_axi_gmem1: gate weight(fp16)
m_axi_gmem2: up weight(fp16)
m_axi_gmem3: down weight(fp16)
```

寄存器：

| 参数 | offset | width |
| --- | ---: | ---: |
| `ap_ctrl` | `0x00` | 32 |
| `x` | `0x10` | 64 |
| `w_gate` | `0x1c` | 64 |
| `w_up` | `0x28` | 64 |
| `w_down` | `0x34` | 64 |
| `out_r` | `0x40` | 64 |

## shape / dtype

```text
batch_size       = 1
row_count        = 1..36（不足 36 由 PS zero-pad）
hidden_size      = 896
intermediate_size= 4864
input/weight     = IEEE fp16 little-endian
output           = IEEE fp32 little-endian
layout           = row-major
```

HLS 源码、导出 IP、测试向量和结果位于：

```text
module/13_swiglu_mlp/hls/
module/13_swiglu_mlp/ip_repo/swiglu_mlp/
module/13_swiglu_mlp/reports/
```

权重中 fp16 subnormal 按当前 HLS `h2f()` 语义视作 0。

## Runtime

```text
opcode: FPGA_OP_RUN_SWIGLU_MLP = 19
TCP: 50052
protocol: OFQWNRQ1/OFQWNRP1
PS wrapper: ps_runtime/src/op_swiglu_mlp.c
Orin backend: orin_runtime/swiglu_mlp_backend.py
```

同一 `layer_id` 的权重上传一次后保留在 PS DDR；后续 decode 请求只发送
激活。切换 layer 时必须重新上传三组完整权重。

Vitis app 编译该 IP 时增加：

```text
XILINX_STANDALONE
HAVE_SWIGLU_MLP_DRIVER
```

未定义 `HAVE_SWIGLU_MLP_DRIVER` 时 wrapper 返回
`FPGA_STATUS_UNSUPPORTED`，RMSNorm、KV/GQA 及其它 opcode 不受影响。

## 状态

原独立 raw server 链路已经上板验证；统一 runtime adapter 已通过本地
protocol/mock smoke test，仍需用包含 `swiglu_mlp` 的 XSA 重新进行一次板端
`RUN_SWIGLU_MLP` 验证。
