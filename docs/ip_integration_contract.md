# HLS IP 接入规范

每个 FPGA 算子在接入 `ps_runtime` 之前，都必须提供下面这些信息。

完整的新增模块操作流程和维护检查清单见 `docs/new_ip_module_guide.md`。

## 必需交付物

```text
1. HLS 源码或导出的 Vivado IP repository。
2. 顶层函数签名。
3. 端口列表和 AXI bundle 名称。
4. 寄存器表或 Vitis 生成的 driver 头文件。
5. 支持的 dtype、shape 和 layout。
6. Python golden reference 和误差范围。
7. 测试向量。
8. 资源占用和时延报告。
```

## 推荐接口模式

```text
s_axi_control : 控制寄存器接口
m_axi_gmem0   : 主输入
m_axi_gmem1   : 权重或第二输入
m_axi_gmem2   : 输出
ap_clk        : PL 时钟
ap_rst_n      : 低有效复位
```

复杂算子可以使用更多 `m_axi` 端口，但必须文档化每个端口的语义。

## 寄存器要求

每个算子至少应该暴露 PS 调度所需的字段：

```text
input_addr
weight_addr 或 input1_addr
output_addr
shape 参数
算子专用标量参数
ap_start / ap_done
```

## Runtime Wrapper 规则

每个 IP 在 PS 端对应一个 wrapper 文件：

```text
op_rmsnorm.c
op_linear.c
op_attention.c
op_mlp.c
op_add.c
op_embedding.c
op_qkv_projection.c
op_rope.c
op_kv_cache.c
op_gqa_repeat.c
op_qk_softmax.c
op_attention_value.c
op_attention_out_proj.c
op_silu.c
op_swiglu_mlp.c
op_lm_head.c
```

wrapper 负责 cache 维护、寄存器写入、启动 IP、等待完成和 output cache invalidate。

如果一个模块属于完整 attention 或 MLP 的内部子模块，优先按照 `docs/qwen25_module_map.md` 中的命名接入，避免不同同学对同一类 IP 使用不同 wrapper 名称。
