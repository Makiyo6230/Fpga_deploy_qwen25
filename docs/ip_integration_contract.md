# HLS IP Integration Contract

Every FPGA operator must provide the following before it can be integrated into `ps_runtime`.

完整的新增模块操作流程和维护检查清单见 `docs/new_ip_module_guide.md`。

## Required Artifacts

```text
1. HLS source or exported Vivado IP repository.
2. Top function signature.
3. Port list and AXI bundle names.
4. Register map or generated Vitis driver header.
5. Supported dtype, shape, and layout.
6. Python golden reference and tolerance.
7. Test vectors.
8. Resource and latency report.
```

## Preferred Interface Pattern

```text
s_axi_control : control registers
m_axi_gmem0   : primary input
m_axi_gmem1   : weight or secondary input
m_axi_gmem2   : output
ap_clk        : PL clock
ap_rst_n      : active-low reset
```

Complex operators may use additional `m_axi` ports, but their semantic meaning must be documented.

## Register Requirements

Each operator should expose enough fields for PS scheduling:

```text
input_addr
weight_addr or input1_addr
output_addr
shape fields
operator-specific scalar fields
ap_start / ap_done
```

## Runtime Wrapper Rule

Each IP gets exactly one PS wrapper file:

```text
op_rmsnorm.c
op_linear.c
op_attention.c
op_mlp.c
op_add.c
```

The wrapper owns cache maintenance, register writes, start/wait, and output invalidation.
