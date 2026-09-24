# 集成测试

后续计划添加的测试：

```text
1. Orin 协议打包/解包测试。
2. PS 请求解析测试。
3. RMSNorm golden vector 测试。
4. Linear、RoPE、GQA Repeat、Softmax、SiLU 单算子 golden vector 测试。
5. Attention 子图测试。
6. MLP 子图测试。
7. RMSNorm -> Linear 两级 buffer 串联测试。
8. Qwen layer smoke test。
9. Decode one token KV cache 测试。
10. Prefill 短序列测试。
```

测试需要对比 FPGA 输出和 Python golden reference，并记录 dtype、shape、误差范围和时延。

当前统一 golden trace 数据目录：

```text
integration_tests/golden_traces/qwen25_0p5b_instruct_full_generation_trace
```

目录中包含 `00_prefill_full_prompt`、`01_decode_token_01` 到 `07_decode_token_07`、`metadata.json` 和 `name_mapping.json`。后续单算子、子图、单层和 decode 测试都优先从这个目录取 `.npy` golden 数据。

当前参考样例是 36 token prefill 和 8 个 decode token。36 只是该样例的 prompt 长度，不是框架限制。
