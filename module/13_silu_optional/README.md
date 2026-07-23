# 13 SiLU 可选模块

对应框架入口：`op_silu.*` / `FPGA_OP_RUN_SILU`。

SiLU 可以作为单算子验证模块，也可以融合进 `13_swiglu_mlp`。如果独立提交，必须写清输入 dtype、近似实现和误差阈值。

