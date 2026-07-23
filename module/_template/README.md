# 模块提交模板

复制这个模板结构到对应模块目录后填写。

## 模块信息

```text
模块名称:
负责人:
当前状态: planning / hls-sim-pass / hls-ip-exported / vivado-tested / ps-tested / orin-tested
支持阶段: prefill / decode / both
数据类型:
输入 shape:
输出 shape:
layout:
```

## 顶层函数

```cpp
// 在这里写 HLS 顶层函数签名
```

## AXI 接口

```text
s_axi_control:
m_axi_gmem0:
m_axi_gmem1:
m_axi_gmem2:
其他端口:
```

## 寄存器字段

```text
ap_start / ap_done
input_addr:
weight_addr:
output_addr:
shape 参数:
模块专用参数:
```

## 测试说明

```text
golden 数据来源:
误差阈值:
已通过测试:
未通过/风险:
```

## 文件放置

```text
hls/           HLS 源码和 testbench
ip_repo/       HLS 导出的 Vivado IP repository
vivado/        单模块 Vivado 工程或连接说明
vitis_ps/      单模块 PS 测试工程或 C 代码
orin_backend/  Python FPGA backend
tests/         测试向量和对比脚本
reports/       综合报告和性能报告
```

