# Module 11 AXU9EGB 真实上板

目标板：

```text
AXU9EGB
xczu9eg-ffvb1156-2-i
PL clock: 96.974 MHz
```

## Vivado 结果

工程：

```text
<vivado_project>\project_test.xpr
```

Block Design 数据流：

```text
PS M_AXI_HPM0_FPD -> AXI Interconnect -> Module11 s_axi_control
Module11 m_axi_gmem0..2 -> SmartConnect -> PS S_AXI_HP0_FPD -> PS DDR
PS pl_clk0 -> IP/AXI clocks
Processor System Reset -> IP/AXI resets
```

实现结果：

```text
Bitstream: <vivado_project>\
           project_test.runs\impl_1\system_wrapper.bit
WNS: +4.208 ns
TNS: 0
Hold slack: +0.018 ns
Failing endpoints: 0
```

## Bare-metal 自测

Vitis workspace：

```text
<vitis_workspace>
```

源码与 ELF：

```text
<vitis_workspace>\m11_baremetal_test\src\main.c
<vitis_workspace>\m11_baremetal_test\Debug\m11_baremetal_test.elf
```

测试顺序为 `T=2`、`T=36`，使用 64-byte aligned fp32 DDR buffers；
启动前 Flush DCache，完成后 Invalidate DCache，输出按 fp32 bit-exact 比较。

无 UART 时，可用 JTAG result words：

```text
0x00003b48  result: 0x50415353 PASS / 0x4641494c FAIL
0x00003b4c  mismatch_count
0x0000c0c0  last_T
0x0000c0c4  last_hw_time_us
```

自动下载脚本：

```powershell
& "D:\Vitis\2021.1\bin\xsct.bat" <vitis_workspace>\run_m11_hw.tcl
```

注意：当前 XSA 生成的 `psu_post_config` 为空。下载脚本必须在
`psu_init` 后显式调用：

```tcl
psu_ps_pl_isolation_removal
psu_ps_pl_reset_config
```

否则 PL 持续处于隔离/复位状态，A53 会在第一次写 HLS AXI-Lite
寄存器时永久等待。

真实 JTAG 结果：

```text
result             = 0x50415353 (PASS)
mismatch_count     = 0
last_T             = 36
last_hw_time_us    = 0x178 = 376 us
```

## Raw TCP 服务

PS 源码：

```text
ps_app/lwip_m11_raw_server.c
```

Vitis app：

```text
<vitis_workspace>\m11_lwip_server
<vitis_workspace>\m11_lwip_server\Debug\m11_lwip_server.elf
```

网络：

```text
Board: 192.168.8.190/24
Orin:  192.168.8.188/24
TCP:   50053
Wire:  little-endian fp32
```

协议：

```text
request:
  "OFM11RQ1" + request_id(u64) + T(u32) + H(u32)
  + residual_bytes(u32) + attention_bytes(u32) + flags(u32)
  + residual_fp32 + attention_fp32

response:
  "OFM11RP1" + request_id(u64) + status(u32) + output_bytes(u32)
  + hw_time_us(u32) + total_time_us(u32) + output_fp32
```

Orin 客户端：

```text
rms/qwen25_0p5b_python_reference/m11_fpga_backend.py
rms/qwen25_0p5b_python_reference/m11_replace_demo.py
```

部署脚本会保留 Orin 原文件备份：

```text
rms/tools/deploy_m11_orin.py
```

Vitis 2021.1 原生 lwIP 不识别 AXU9EGB 的 JLSemi JL2121 PHY，会把未知
PHY 误走 Marvell 初始化路径。最终修复文件为：

```text
<source_workspace>\xemacpsif_physpeed.c
```

它为未知 PHY 增加标准 IEEE link/partner-ability 检查。创建并生成 Vitis
Platform 后，用该文件替换 BSP 内同名文件，再 Build BSP 和 Application：

```text
<workspace>/<platform>/psu_cortexa53_0/<domain>/bsp/psu_cortexa53_0/
libsrc/lwip211_v1_5/src/contrib/ports/xilinx/netif/xemacpsif_physpeed.c
```

不要在替换后再次 Generate Platform，否则修复可能被覆盖。修复并重新下载
ELF 后，Windows 与 Orin 均可 Ping `192.168.8.190`，TCP 50053 可连接。

真实 Orin -> AXU9EGB 结果：

```text
T=2:  mismatch=0, max_abs=0, hw=22 us,  total=31 us
T=36: mismatch=0, max_abs=0, hw=376 us, total=477 us
Qwen single-token response: "我是"
Qwen backend: raw-ethernet, endpoint=192.168.8.190:50053
Qwen 8-token response: "我是Qwen，由阿里云开发"
Generated IDs: 104198, 48, 16948, 3837, 67071, 102661, 99718, 100013
8-token generation: 3.7752 s, 2.1191 token/s
```

## 当前验证

```text
HLS CSim/CSynth/CoSim                    PASS
Vivado implementation/timing/bitstream  PASS
Bare-metal ELF build                     PASS
lwIP BSP + server ELF build              PASS
Orin local-fp32 T=2/T=36                 PASS
Orin -> Windows mock raw TCP T=2/T=36    PASS
Real JTAG bare-metal T=2/T=36            PASS (bit-exact)
Windows/Orin -> AXU9EGB Ping/TCP          PASS
Real Orin -> AXU9EGB T=2/T=36            PASS (bit-exact)
Qwen one-token with FPGA Module 11       PASS ("我是")
Qwen eight-token with FPGA Module 11     PASS ("我是Qwen，由阿里云开发")
```
