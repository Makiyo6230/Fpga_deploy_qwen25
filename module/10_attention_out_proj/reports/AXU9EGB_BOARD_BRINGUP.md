# Module 10 AXU9EGB 真实上板

目标：

```text
Board: AXU9EGB / xczu9eg-ffvb1156-2-i
Kernel: attention_output_projection
Shape: x/y [T,896], weight [896,896], fp32
```

## 统一 Vivado 工程

Module 4、10、11 已集成到同一个 Block Design：

```text
<vivado_project>
```

数据通路：

```text
PS M_AXI_HPM -> AXI Interconnect -> Module 4/10/11 s_axi_control
Module 4/10/11 m_axi -> SmartConnect (10 SI) -> PS S_AXI_HP0_FPD
```

产物：

```text
Bitstream:
  <vivado_project>\
  project_m4_m10.runs\impl_1\system_wrapper.bit

XSA:
  <vivado_project>\system_wrapper.xsa
```

实现结果：

```text
WNS = +3.504 ns
TNS = 0
WHS = +0.010 ns
Failing endpoints = 0
All timing constraints met
```

Module 10 AXI-Lite 地址：

```text
0x80010000
```

## Bare-metal 测试

源码：

```text
ps_app/baremetal_test.c
```

测试使用 fp32 identity weight，理论输出严格等于输入。依次运行 `T=2`
和 `T=36`，包含 DDR cache flush/invalidate、驱动寄存器设置、start/done
轮询和 bit-exact 比较。

编译产物：

```text
<vitis_workspace>\m10_baremetal_test\Debug\m10_baremetal_test.elf
```

运行：

```powershell
& "D:\Vitis\2021.1\bin\xsct.bat" <vitis_workspace>\run_m10_hw.tcl
```

真实板卡结果：

```text
result          = 0x50415353 (PASS)
last_T          = 36
mismatch_count  = 0
hw_time_us      = 2,155,871
```

`hw_time_us` 是从 `ap_start` 到 `ap_done` 的板端实测时间，包含 HLS IP
通过 PS DDR 完成输入、权重读取和输出写回的时间。
