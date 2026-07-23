# 05 RoPE 模块

对应框架入口：`op_rope.*` / `FPGA_OP_RUN_ROPE`。

必须写清 position offset、cos/sin 表格式、Q/K 输入输出 layout，以及 prefill 和 decode 是否共用同一个实现。

