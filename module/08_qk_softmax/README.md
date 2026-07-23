# 08 QK MatMul + Mask + Softmax 模块

对应框架入口：`op_qk_softmax.*` / `FPGA_OP_RUN_QK_SOFTMAX`。

必须写清 scale、mask、softmax 数值稳定策略、prefill `[14, T, T]` 和 decode `[14, 1, L]` 的支持情况。

