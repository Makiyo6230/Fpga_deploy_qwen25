# 部署与烧录流程

本文说明当前框架最终怎样部署到 Orin + Zynq UltraScale+ MPSoC 板卡，以及多个 FPGA 模块和 PS 程序之间的关系。

## 最终产物

完整系统不是只烧一个 HLS 模块，而是由三类产物共同工作：

```text
1. PL bitstream
   Vivado 生成的 .bit，里面包含多个 HLS IP。

2. PS 程序
   Vitis 生成的 .elf，运行在 Zynq PS A53 上，负责网口通信、DDR buffer、cache 维护和 AXI-Lite 调度。

3. Orin Python 程序
   运行 Qwen 主推理流程，通过参数选择哪些模块走 FPGA backend，并通过网口向 PS 发请求。
```

## 多个模块是否一起烧录

是。多个 HLS IP 应该先导入同一个 Vivado 工程，在 Block Design 中连接好，然后生成一个总 bitstream：

```text
RMSNorm IP
QKV Projection IP
RoPE IP
KV Cache IP
QK Softmax IP
Attention Value IP
Attention Out Projection IP
SwiGLU MLP IP
Residual Add IP
        |
        v
同一个 Vivado Block Design
        |
        v
一个总 .bit
```

普通 FPGA 烧录是整体覆盖式配置。也就是说，烧新的 `.bit` 会替换 PL 里原来的逻辑。不能把多个独立 `.bit` 随便叠加烧入，除非专门设计 Partial Reconfiguration。当前项目先不走局部重配置。

## 这些模块是不是一堆函数供 PS 调用

从软件视角看，可以这样理解：PL 里的每个 HLS IP 很像一个“硬件函数”。

但它不是 C 函数调用，而是 PS 通过寄存器和 DDR 地址控制硬件：

```text
PS 写 AXI-Lite 寄存器：
  input_addr
  weight_addr
  output_addr
  shape 参数
  ap_start

PL IP 从 DDR 读输入/权重：
  m_axi_gmem0
  m_axi_gmem1

PL IP 计算后写回 DDR：
  m_axi_gmem2

PS 等 ap_done：
  invalidate output cache
  读取 output buffer
```

所以 PS 不是直接调用 C 函数，而是“配置硬件 IP 的寄存器 + 等硬件完成”。

## 推荐部署步骤

```text
1. 同学把模块代码提交到 module/ 对应子目录。
2. 集成人检查 HLS 顶层函数、AXI 接口、shape、dtype、layout 和 golden 测试。
3. Vitis HLS 导出每个模块的 Vivado IP repository。
4. Vivado 新建或更新 Block Design。
5. 添加 Zynq UltraScale+ PS。
6. 导入多个 HLS IP repository。
7. 连接 AXI-Lite 控制通路。
8. 连接 m_axi 数据通路到 PS DDR 的 HP/HPC 端口。
9. 分配每个 IP 的 AXI-Lite base address。
10. 综合、实现、生成 bitstream。
11. 导出硬件平台 XSA。
12. Vitis 基于 XSA 编译 PS .elf。
13. 通过 JTAG 下载 .bit 和 .elf 到板卡调试。
14. PS 程序启动 TCP server。
15. Orin Python 通过网口连接 PS，并用 FPGA backend 替换指定模块。
```

## 上电后是否需要重新烧录

如果只是通过 JTAG 临时下载 `.bit`，板卡断电或重启后 PL 配置通常会丢失，需要重新下载。后期如果把 bitstream 和启动文件固化到 SD/eMMC/QSPI 的 boot 镜像中，板卡上电可以自动加载，不需要每次手动烧录。

PS 程序同理：调试阶段常用 JTAG 下载 `.elf`；部署阶段应做成启动镜像或由板上系统自动启动。

