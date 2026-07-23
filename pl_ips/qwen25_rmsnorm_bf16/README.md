# qwen25_rmsnorm_bf16

这是通用 RMSNorm HLS IP 的参考接口模板。

同一个 IP 支持：

```text
prefill: row_count = seq_len
decode : row_count = 1
不同层 : 传入不同 layer 的 weight 地址
```

当前固定模型参数：

```text
hidden_size = 896
dtype = BF16 uint16 little-endian
```

`row_count` 不再按旧测试场景写死为 36。实际可处理长度由 PS runtime buffer、DDR 容量和 HLS 综合结果决定。

后续真正综合时，可以把 `qwen25_rmsnorm_bf16.cpp` 放入 Vitis HLS 工程，并导出同名 IP。

