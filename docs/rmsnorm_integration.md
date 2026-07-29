# RMSNorm 接入方案

## 当前已验证链路

当前 Orin 框架入口已经适配通用 runtime 协议，并保留旧 raw server 回退：

```text
Orin qwen2_generate_fpga.py
  --fpga-modules rmsnorm
        |
        | OFQWNRQ1/OFQWNRP1, opcode=RUN_RMSNORM
        v
ps_runtime/src/fpga_tcp_server.c
        |
        v
ps_runtime/src/fpga_runtime.c
        |
        v
ps_runtime/src/op_rmsnorm.c
        |
        | xrmsnorm_layer0_prefill driver
        v
rmsnorm_layer0_prefill HLS IP
```

运行命令：

```text
python -m orin_runtime.qwen2_generate_fpga \
  --model-path /home/nvidia/models/Qwen2.5-0.5B-Instruct \
  --device cuda:0 \
  --dtype float16 \
  --fpga-host 192.168.1.10 \
  --fpga-port 50052 \
  --fpga-modules rmsnorm \
  --fpga-ping
```

当前限制：

```text
hidden_size = 896
row_count   = 1..36
wire dtype  = BF16 uint16 little-endian
HLS top     = rmsnorm_layer0_prefill
PS driver   = xrmsnorm_layer0_prefill.*
protocol    = OFQWNRQ1/OFQWNRP1
base addr   = 0xA0000000
```

若 prompt 超过 36 token，先使用：

```text
--prefill-chunk-size 36
```

## 通用 RMSNorm 目标接口

本项目中的未来通用 RMSNorm 正式名称为：

```text
qwen25_rmsnorm_bf16
```

它是一个通用 Qwen2.5 BF16 RMSNorm IP，不绑定 layer0，也不绑定 prefill。

## 设计目标

```text
Qwen2.5
hidden_size = 896
BF16 输入输出
支持 row_count 参数
prefill 和 decode 都可复用
不同 layer 通过传入不同 weight 地址复用
```

## 通用算子接口

HLS 顶层函数：

```c
void qwen25_rmsnorm_bf16(
    const bf16_t *input_r,
    const bf16_t *weight,
    bf16_t *output_r,
    int row_count,
    float eps
);
```

其中：

```text
prefill: row_count = seq_len
decode : row_count = 1
不同层 : 传不同 layer 的 weight DDR 地址
```

## 支持范围

框架不再写死 `row_count <= 36`。

实际可处理的 `row_count` 由以下因素共同决定：

```text
1. Orin 发送的 input_bytes。
2. PS runtime 分配的 activation/output buffer 容量。
3. 板卡 DDR 容量。
4. HLS IP 综合后对可变循环的时序和性能结果。
```

当前仍固定：

```text
hidden_size = 896
input dtype = BF16 uint16 little-endian
output dtype = BF16 uint16 little-endian
```

## PS Runtime 接入点

Runtime wrapper：

```text
ps_runtime/src/op_rmsnorm.c
ps_runtime/include/op_rmsnorm.h
```

该 wrapper 负责：

```text
1. 检查 row_count > 0 和 hidden_size = 896。
2. Flush input、weight、output buffer。
3. 写 HLS IP 寄存器：
   - input_r
   - weight
   - output_r
   - row_count
   - eps
4. 启动 IP。
5. 轮询 IsDone。
6. Invalidate output buffer。
```

## Vitis Driver

Vitis 应生成：

```text
xqwen25_rmsnorm_bf16.h
xqwen25_rmsnorm_bf16.c
xqwen25_rmsnorm_bf16_hw.h
```

未来切到通用 `qwen25_rmsnorm_bf16` driver 时，编译 `ps_runtime` 可定义：

```text
XILINX_STANDALONE
HAVE_QWEN25_RMSNORM_BF16_DRIVER
```

当前板端验证仍使用 legacy `xrmsnorm_layer0_prefill` fallback。这个 fallback
保留是有意的，因为当前 bitstream 中已验证的 RMSNorm IP 仍是固定 36 行
legacy IP。

## 未来协议映射

通用 runtime 协议：

```text
OFQWNRQ1 + request_id + opcode + flags + payload_bytes + reserved
RUN_RMSNORM payload:
  row_count + hidden_size + eps_bits + input_bytes + weight_bytes + input_bf16 + weight_bf16
```

当前 Orin 侧 `orin_runtime/rmsnorm_backend.py` 默认使用 `OFQWNRQ1`。板端通用
TCP server 是 `ps_runtime/src/fpga_tcp_server.c`，opcode dispatch 在
`ps_runtime/src/fpga_runtime.c`，legacy IP 的具体控制逻辑放在
`ps_runtime/src/op_rmsnorm.c`。等 `qwen25_rmsnorm_bf16` driver 上板验证后，再把
该 wrapper 从 `xrmsnorm_layer0_prefill` 切到通用 `xqwen25_rmsnorm_bf16` driver。
