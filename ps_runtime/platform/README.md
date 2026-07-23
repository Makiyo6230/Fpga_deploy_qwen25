# 平台说明

该目录用于记录板卡相关的 Vitis/Vivado 接入说明。

预期上板流程：

```text
1. 在 Vivado 中添加所有导出的 HLS IP repository。
2. 通过 SmartConnect 把 PS M_AXI_HPM 接到每个 IP 的 s_axi_control。
3. 通过 PS S_AXI_HP/HPC 端口，把各 IP 的 m_axi 接到 PS DDR。
4. 导出包含 bitstream 的 XSA。
5. 使用 ps_runtime/src 编译 PS 端 runtime 应用。
```

当 Vitis 生成 `xparameters.h` 后，需要把生成的 base address 宏映射到 `ip_registry.c` 使用的 `FPGA_*_BASEADDR` 定义。

## RMSNorm 第一个接入目标

正式接入时建议使用通用 IP 名：

```text
qwen25_rmsnorm_bf16
```

需要把 Vitis HLS 生成的 driver 文件加入 PS application 的 include/source 路径，并在编译时定义：

```text
XILINX_STANDALONE
HAVE_QWEN25_RMSNORM_BF16_DRIVER
```

预期生成的 driver：

```text
xqwen25_rmsnorm_bf16.h
xqwen25_rmsnorm_bf16.c
xqwen25_rmsnorm_bf16_hw.h
```

`ps_runtime/src/op_rmsnorm.c` 已经优先支持通用 driver。
