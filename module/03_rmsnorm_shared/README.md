# 03 RMSNorm 共享模块

对应框架入口：`op_rmsnorm.*` / `FPGA_OP_RUN_RMSNORM`。

该模块不绑定 `layer0`、`prefill` 或 `decode`。只要输入为 `[row_count, 896]`，同一个 IP 应能复用于 attention 前 RMSNorm、MLP 前 RMSNorm、final RMSNorm、prefill 和 decode。

