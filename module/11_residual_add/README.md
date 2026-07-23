# 11 Residual Add 模块

对应框架入口：`op_add.*` / `FPGA_OP_RUN_ADD`。

用于 attention residual add 和 MLP residual add。必须支持 `[row_count, 896]`，其中 row_count 由 prefill/decode 当前 token 数决定。

