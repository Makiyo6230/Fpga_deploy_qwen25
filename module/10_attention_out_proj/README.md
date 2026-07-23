# 10 Attention Output Projection 模块

对应框架入口：`op_attention_out_proj.*` / `FPGA_OP_RUN_ATTENTION_OUT_PROJ`。

负责 attention context 到 hidden_size=896 的输出投影。必须写清权重 layout、输入 layout 和输出 `[T, 896]`。

