# 09 Attention Value Sum 模块

对应框架入口：`op_attention_value.*` / `FPGA_OP_RUN_ATTENTION_VALUE`。

负责 softmax probability 乘 V，输出 attention context。必须写清 probability dtype、V layout 和输出 layout。

