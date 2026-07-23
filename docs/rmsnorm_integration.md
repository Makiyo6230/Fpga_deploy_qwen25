# 通用 RMSNorm 接入方案

本项目中的 RMSNorm 正式名称为：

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

编译 `ps_runtime` 时定义：

```text
XILINX_STANDALONE
HAVE_QWEN25_RMSNORM_BF16_DRIVER
```

本框架不再依赖旧 RMS 工程路径，也不再保留旧 IP driver 兼容分支。

## 协议映射

新 runtime 协议：

```text
OFQWNRQ1 + request_id + opcode + flags + payload_bytes + reserved
RUN_RMSNORM payload:
  row_count + hidden_size + eps_bits + input_bytes + weight_bytes + input_bf16 + weight_bf16
```

Orin 侧 `orin_runtime/rmsnorm_backend.py` 已经使用新 runtime 协议。

