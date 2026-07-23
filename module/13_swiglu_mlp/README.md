# 13 SwiGLU MLP 模块

对应框架入口：`op_swiglu_mlp.*` / `FPGA_OP_RUN_SWIGLU_MLP`。

负责 gate projection、up projection、SiLU、逐元素乘和 down projection。Qwen2.5-0.5B 的 intermediate_size 为 4864，hidden_size 为 896。

