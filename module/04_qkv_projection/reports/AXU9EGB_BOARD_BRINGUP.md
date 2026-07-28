# Module 4 QKV AXU9EGB 真实上板

目标：

```text
Board: AXU9EGB / xczu9eg-ffvb1156-2-i
Kernel: qkv_proj
x: [T,896]
q: [T,896]
k/v: [T,128]
dtype: fp32
```

## 统一 Vivado 工程

Module 4、10、11 已集成到同一个 Block Design：

```text
<vivado_project>
```

Module 4 的 4 个 `m_axi` 与 Module 10/11 的 6 个 `m_axi` 共用一个
10-SI SmartConnect，并通过 `S_AXI_HP0_FPD` 访问 PS DDR。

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

Module 4 AXI-Lite 地址：

```text
0x80020000
```

## Bare-metal 测试

源码：

```text
ps_app/baremetal_test.c
```

测试权重：

```text
Wq = identity [896,896]
Wk = first-128-row identity [128,896]
Wv = first-128-row identity [128,896]
bq/bk/bv = exactly representable binary fractions
```

因此预期输出可直接按 `x + bias` 做 fp32 bit-exact 比较。测试依次运行
`T=2` 和 `T=36`，覆盖所有 10 个 64-bit pointer 参数、4 个 AXI master、
cache 维护和 start/done 控制。

编译产物：

```text
<vitis_workspace>\m4_baremetal_test\Debug\m4_baremetal_test.elf
```

运行：

```powershell
& "D:\Vitis\2021.1\bin\xsct.bat" <vitis_workspace>\run_m4_hw.tcl
```

真实板卡结果：

```text
result          = 0x50415353 (PASS)
last_T          = 36
q_mismatches    = 0
k_mismatches    = 0
v_mismatches    = 0
hw_time_us      = 2,771,833
```

`hw_time_us` 是从 `ap_start` 到 `ap_done` 的板端实测时间，包含全部
Q/K/V 权重、输入读取和输出写回 PS DDR 的时间。
