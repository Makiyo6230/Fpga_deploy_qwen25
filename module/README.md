# FPGA 模块 PR 投递目录

这个目录用于多人协作提交 FPGA 模块。每个同学只需要把自己负责模块的代码和资料放到对应子文件夹，然后通过 GitHub PR 提交。

这里是“模块投递区”，不是最终运行目录。我们会从这里逐步整理并集成到：

```text
pl_ips/              HLS IP manifest 和导出 IP 信息
ps_runtime/          Zynq PS 侧 C wrapper 和调度代码
orin_runtime/        Orin 侧 Python FPGA backend
integration_tests/   golden 数据对比测试
```

## PR 提交规则

每个模块 PR 尽量只修改自己负责的子目录，例如：

```text
module/04_qkv_projection/
module/05_rope/
module/08_qk_softmax/
```

不要直接修改 `ps_runtime/`、`orin_runtime/`、`pl_ips/` 的正式框架代码，除非已经和集成人确认。这样可以避免多人同时改同一个 runtime 文件导致冲突。

## 每个模块建议提交的内容

```text
hls/           HLS C/C++ 源码、头文件、testbench。
ip_repo/       Vitis HLS 导出的 Vivado IP repository。
vivado/        单模块 Vivado 测试工程、Block Design 截图、地址表或说明。
vitis_ps/      单模块 PS 测试代码，包含 IP 控制、DDR buffer、cache 操作、网口通信等。
orin_backend/  单模块 Python FPGA backend，包含 payload 打包、dtype 转换、通信调用。
tests/         输入/输出样例、golden 对比脚本、误差阈值说明。
reports/       HLS/Vivado 综合报告、资源占用、latency、II、频率。
```

如果文件很大，尤其是完整 Vivado 工程、bitstream、trace 数据，请先只提交必要源码、IP repository、报告和说明，超大文件单独沟通存放方式。

## 必须写清楚的接口信息

```text
1. 顶层函数名和函数签名。
2. 输入/输出 tensor 的 shape、dtype、layout。
3. AXI-Lite 控制寄存器字段。
4. m_axi 端口对应的数据含义。
5. PS DDR buffer 的读写顺序。
6. cache flush / invalidate 要求。
7. 测试使用的 golden 数据路径。
8. 当前支持 prefill、decode，还是二者都支持。
```

统一 golden trace 数据在：

```text
../integration_tests/golden_traces/qwen25_0p5b_instruct_full_generation_trace
```

## 当前模块列表

| 目录                        | 模块                        | 说明                                       |
| --------------------------- | --------------------------- | ------------------------------------------ |
| `01_embedding_optional`   | Token Embedding             | 可选，早期可继续放 Orin                    |
| `03_rmsnorm_shared`       | RMSNorm                     | attention 前、MLP 前、final RMSNorm 共享   |
| `04_qkv_projection`       | Q/K/V Projection            | Qwen attention 的 Q、K、V 线性投影         |
| `05_rope`                 | RoPE                        | Q/K 旋转位置编码                           |
| `06_kv_cache_update`      | KV Cache Update             | decode/prefill KV cache 写入               |
| `07_gqa_repeat`           | GQA Repeat                  | 2 个 KV heads 扩展到 14 个 attention heads |
| `08_qk_softmax`           | QK MatMul + Mask + Softmax  | attention score 和 softmax                 |
| `09_attention_value`      | Attention Value Sum         | softmax probability 乘 V                   |
| `10_attention_out_proj`   | Attention Output Projection | attention 输出投影                         |
| `11_residual_add`         | Residual Add                | attention/MLP 残差加                       |
| `13_silu_optional`        | SiLU                        | 可独立验证，也可融合进 SwiGLU MLP          |
| `13_swiglu_mlp`           | SwiGLU MLP                  | gate/up/silu/down 计算                     |
| `16_lm_head_optional`     | LM Head + Argmax            | 可选，早期可继续放 Orin                    |
| `99_fused_layer_optional` | Fused Layer                 | 后期完整 attention/MLP/layer 融合优化      |
