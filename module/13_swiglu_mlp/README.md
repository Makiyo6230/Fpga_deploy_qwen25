# 13 SwiGLU MLP 模块

对应框架入口：`op_swiglu_mlp.*` / `FPGA_OP_RUN_SWIGLU_MLP`。

负责 gate projection、up projection、SiLU、逐元素乘和 down projection。Qwen2.5-0.5B 的 intermediate_size 为 4864，hidden_size 为 896。

当前交付已接入统一 `OFQWNRQ1/OFQWNRP1` runtime：

```text
orin_runtime/swiglu_mlp_backend.py
ps_runtime/src/op_swiglu_mlp.c
FPGA_OP_RUN_SWIGLU_MLP = 19
```

接口、限制、验证命令见 `docs/swiglu_mlp_integration.md` 和
`pl_ips/swiglu_mlp.yaml`。

