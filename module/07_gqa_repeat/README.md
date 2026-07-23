# 07 GQA Repeat 模块

对应框架入口：`op_gqa_repeat.*` / `FPGA_OP_RUN_GQA_REPEAT`。

Qwen2.5-0.5B 为 14 个 attention heads、2 个 KV heads，repeat 倍数为 7。必须写清输出 `[T, 14, 64]` 的排列。

