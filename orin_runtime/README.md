# Orin 侧运行时

这是 Orin 侧 Python 客户端框架，用于调用 Zynq PS 上运行的 FPGA runtime。

该目录后续会被 Orin 上的 Qwen2.5 推理代码导入。

第一阶段目标：

```text
run_rmsnorm(hidden_states, weight, eps)
```

后续目标：

```text
run_layer(layer_id, hidden_states, kv_cache)
run_prefill(input_ids)
run_decode_one_token(token, kv_cache)
```
