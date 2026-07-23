# 04 Q/K/V Projection 模块

对应框架入口：`op_qkv_projection.*` / `FPGA_OP_RUN_QKV_PROJECTION`。

必须写清 Q、K、V 权重 layout，以及输出 Q `[T, 14, 64]`、K/V `[T, 2, 64]` 的内存排列。

