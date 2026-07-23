# 16 LM Head + Argmax 可选模块

对应框架入口：`op_lm_head.*` / `FPGA_OP_RUN_LM_HEAD`。

早期可以继续放在 Orin 侧执行。若提交 FPGA 版本，必须说明是否输出完整 vocab logits，还是只返回 top-k / argmax token。

