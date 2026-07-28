# Module 4 QKV 逐步验证总结

本文总结 `<source_workspace>\module4_qkv` 这一部分已经做过的工作：每一步做了什么、使用了哪些代码、如何验证通过，以及目前完整 RTL cosim 的限制在哪里。

## 1. 验证目标

目标是验证 Qwen2.5-0.5B-Instruct 第 0 层 Attention 里的 Q/K/V Linear Projection 是否可以被正确搬到 FPGA/HLS 流程中。

对应数学计算是：

```text
q = x @ Wq^T + bq
k = x @ Wk^T + bk
v = x @ Wv^T + bv
```

真实尺寸是：

```text
T = 36
H = 896
Q_OUT = 896
K_OUT = 128
V_OUT = 128
```

其中：

- `x` 来自 `attention_input_after_rmsnorm.npy`。
- `Wq/bq/Wk/bk/Wv/bv` 来自本地 `model.safetensors`。
- Python 输出作为上层 golden 对齐对象。
- C++ 输出作为 HLS kernel 的直接软件参考。
- HLS CSim 和 RTL CoSim 用同一套 `.bin` 输入输出文件做对比。

## 2. 第一步：确认并导出真实模型权重

使用的模型文件：

```text
<source_workspace>\models\Qwen2.5-0.5B-Instruct\model.safetensors
```

使用的代码：

```text
module4_qkv/export_qkv_weights.py
```

关键逻辑：

- 直接读取 safetensors header。
- 找到第 0 层的 Q/K/V projection tensor。
- 支持 `BF16/F16/F32` 读取。
- 将 BF16 权重转换为 fp32。
- 保存为 `qkv_reference.py` 可以直接读取的 `.npy` 文件。

关键代码位置：

```text
export_qkv_weights.py
  load_st_header()
  find_tensor_file()
  bf16_bytes_to_fp32()
  read_tensor_fp32()
```

导出命令：

```powershell
cd <source_workspace>\module4_qkv
..\.venv\Scripts\python.exe export_qkv_weights.py `
  <source_workspace>\models\Qwen2.5-0.5B-Instruct `
  --layer 0 `
  --out-dir layer0_qkv
```

导出的文件：

```text
layer0_qkv/q_proj.weight.npy
layer0_qkv/q_proj.bias.npy
layer0_qkv/k_proj.weight.npy
layer0_qkv/k_proj.bias.npy
layer0_qkv/v_proj.weight.npy
layer0_qkv/v_proj.bias.npy
```

验证方式：

- 确认 tensor 名存在。
- 确认 shape 正确：

```text
q_proj.weight.npy [896,896]
q_proj.bias.npy   [896]
k_proj.weight.npy [128,896]
k_proj.bias.npy   [128]
v_proj.weight.npy [128,896]
v_proj.bias.npy   [128]
```

结论：真实 Qwen2.5 layer0 Q/K/V 权重已成功导出。

## 3. 第二步：Python Reference 计算与 golden 对齐

使用的代码：

```text
module4_qkv/qkv_reference.py
```

这一步做的事情：

- 读取 trace 输入 `attention_input_after_rmsnorm.npy`。
- 读取真实导出的 `layer0_qkv/*.npy` 权重。
- 用 numpy 计算 Q/K/V。
- 保存 fp16 `.npy` 输出，用于和 golden trace 对比。
- 额外导出 fp32 `.bin` 文件，供 C++ reference 和 HLS testbench 使用。

核心代码逻辑：

```python
def linear_fp32_acc(x_f32, W_f32, b_f32):
    y = x_f32 @ W_f32.T
    y += b_f32[None, :]
    return y
```

运行命令：

```powershell
cd <source_workspace>\module4_qkv
mingw32-make py-real WEIGHTS=layer0_qkv
```

生成的关键文件：

```text
out/attention_q_projection.npy
out/attention_k_projection.npy
out/attention_v_projection.npy
out/x.bin
out/Wq.bin
out/bq.bin
out/Wk.bin
out/bk.bin
out/Wv.bin
out/bv.bin
out/q_ref_fp32.bin
out/k_ref_fp32.bin
out/v_ref_fp32.bin
out/dims.txt
```

实测结果：

```text
[input] x shape=(1,36,896) dtype=float16
[weights] loaded real weights from layer0_qkv
[out] attention_q_projection.npy shape=(1, 36, 896) dtype=float16
[out] attention_k_projection.npy shape=(1, 36, 128) dtype=float16
[out] attention_v_projection.npy shape=(1, 36, 128) dtype=float16
[bin] dumped fp32 bins + dims.txt to out
[cmp] attention_q_projection.npy: max_abs_diff=0.00390625
[cmp] attention_k_projection.npy: max_abs_diff=3.05176e-05
[cmp] attention_v_projection.npy: max_abs_diff=1.52588e-05
```

通过标准：

- shape 与 golden trace 一致。
- 与 golden trace 的误差在 fp16 舍入范围内。
- `out/*.bin` 成功导出，后续 C++/HLS 使用同一批数据。

结论：Python reference 与真实 golden trace 对齐。

## 4. 第三步：C++ Reference 与 Python fp32 对齐

使用的代码：

```text
module4_qkv/qkv_reference.cpp
module4_qkv/compare_py_cpp.py
```

这一步做的事情：

- `qkv_reference.cpp` 读取 Python 导出的 fp32 `.bin`。
- 使用三重循环实现 Q/K/V linear。
- 输出 C++ 计算结果。
- `compare_py_cpp.py` 对比 Python fp32 reference 与 C++ fp32 输出。

C++ 核心计算：

```cpp
for (int t = 0; t < T; ++t) {
    for (int o = 0; o < OUT; ++o) {
        float acc = 0.0f;
        for (int h = 0; h < H; ++h) acc += xrow[h] * wrow[h];
        y[static_cast<size_t>(t) * OUT + o] = acc + b[o];
    }
}
```

运行命令：

```powershell
cd <source_workspace>\module4_qkv
mingw32-make cpp compare
```

实测结果：

```text
[dims] T=36 H=896 Q_OUT=896 K_OUT=128 V_OUT=128
[out] wrote q/k/v_cpp_fp32.bin to out/
[q] max_abs=1.335e-05 mean_abs=2.073e-07 -> PASS
[k] max_abs=7.629e-06 mean_abs=1.778e-07 -> PASS
[v] max_abs=1.043e-07 mean_abs=1.032e-08 -> PASS
RESULT: PASS
```

通过标准：

```text
max_abs < 1e-3
```

结论：C++ reference 与 Python fp32 reference 对齐，可以作为 HLS kernel 的直接软件基准。

## 5. 第四步：Windows Makefile 与本地环境修复

使用的代码：

```text
module4_qkv/Makefile
```

这一步做的事情：

- 修复 Windows 下 `.exe` 可执行文件后缀。
- 修复 Windows 下运行方式，从 `./xxx` 改成 `.\xxx.exe`。
- 自动优先使用仓库虚拟环境：

```text
../.venv/Scripts/python.exe
```

关键目标：

```text
py
py-real
cpp
compare
compare-golden
hls-csim
hls-synth
```

验证命令：

```powershell
cd <source_workspace>\module4_qkv
mingw32-make py-real WEIGHTS=layer0_qkv
mingw32-make cpp compare
mingw32-make hls-csim
```

结论：Windows 下 Python、C++、HLS CSim 的本地命令链路已经可以正常跑通。

## 6. 第五步：实现 HLS Kernel

使用的代码：

```text
module4_qkv/hls/qkv_kernel.hpp
module4_qkv/hls/qkv_kernel.cpp
```

`qkv_kernel.hpp` 做的事情：

- 定义默认真实尺寸：

```text
H = 896
A = 14
KVH = 2
D = 64
Q_OUT = 896
K_OUT = 128
V_OUT = 128
T_MAX = 64
```

- 后来增加了宏覆盖能力，用于小尺寸 RTL cosim：

```text
QKV_H
QKV_A
QKV_KVH
QKV_D
QKV_T_MAX
QKV_*_DEPTH
```

`qkv_kernel.cpp` 做的事情：

- 使用同一个 `linear_layer()` 分别计算 Q/K/V。
- 内层 MAC 循环加 `#pragma HLS PIPELINE II = 1`。
- 顶层 `qkv_proj()` 使用 `m_axi` 接口连接大数组。
- `T` 和 `return` 使用 `s_axilite` 控制接口。

核心 HLS 计算：

```cpp
for (int h = 0; h < H; ++h) {
#pragma HLS PIPELINE II = 1
    acc += (acc_t)x[t * H + h] * (acc_t)W[o * H + h];
}
y[t * OUT + o] = (data_t)(acc + (acc_t)b[o]);
```

接口关键点：

```text
x       -> gmem0
Wq/Wk/Wv -> gmem1
bq/bk/bv -> gmem2
q/k/v    -> gmem3
T        -> s_axilite
return   -> s_axilite
```

为什么要加 `depth`：

- Vitis HLS RTL cosim 需要知道每个 `m_axi` 端口的最大访问深度。
- 不加 depth 会报错。
- 完整尺寸 depth 按 `T_MAX` 和输出维度计算。

结论：HLS kernel 已经实现，并且同一份源码可以用于 g++ CSim、Vitis HLS CSynth、RTL cosim。

## 7. 第六步：HLS Testbench 验证

使用的代码：

```text
module4_qkv/hls/qkv_tb.cpp
```

这一步做的事情：

- 读取 `dims.txt`。
- 检查输入尺寸是否与 kernel 编译尺寸一致。
- 读取 Python 生成的 `x/W/b/ref` 二进制文件。
- 调用 `qkv_proj()`。
- 将 kernel 输出与 Python fp32 reference 对比。

关键检查逻辑：

```cpp
bool ok = maxabs < 1e-3;
```

CoSim 相关修复：

- RTL cosim wrapper 会按 `m_axi depth` 访问 buffer。
- 如果 testbench 只按运行时 `T` 分配，`T < T_MAX` 时可能触发越界或 `SIGSEGV`。
- 因此 `x/q/k/v` 按 `T_MAX` 分配，只比较真实 `T` 对应的元素。

关键逻辑：

```cpp
std::vector<float> x((size_t)T_MAX * H, 0.0f);
auto x_used = read_bin(p("x.bin"), (size_t)T * H);
for (size_t i = 0; i < x_used.size(); ++i) x[i] = x_used[i];

std::vector<float> q((size_t)T_MAX * Q_OUT);
std::vector<float> k((size_t)T_MAX * K_OUT);
std::vector<float> v((size_t)T_MAX * V_OUT);
```

验证命令：

```powershell
cd <source_workspace>\module4_qkv
mingw32-make hls-csim
```

实测结果：

```text
[tb] T=36 H=896 Q_OUT=896 K_OUT=128 V_OUT=128
[q] max_abs=1.335e-05 mean_abs=2.073e-07 -> PASS
[k] max_abs=7.629e-06 mean_abs=1.778e-07 -> PASS
[v] max_abs=1.043e-07 mean_abs=1.032e-08 -> PASS
RESULT: PASS
```

结论：HLS kernel 在 C 级仿真中与 Python fp32 reference 对齐。

## 8. 第七步：真实尺寸 Vitis HLS 流程

使用的代码：

```text
module4_qkv/hls/run_hls.tcl
```

这一步做的事情：

- 打开 HLS project。
- 设置 top function 为 `qkv_proj`。
- 添加 kernel 和 testbench。
- 使用本机已安装器件：

```tcl
set_part {xczu5ev-fbvb900-2-i}
```

- 设置时钟：

```tcl
create_clock -period 4 -name default
```

- 使用绝对路径传入 `out`，避免 HLS 生成目录下找不到 `dims.txt`：

```tcl
set bin_dir [file normalize "../out"]
csim_design -argv $bin_dir
csynth_design
cosim_design -argv $bin_dir
```

运行命令：

```powershell
cd <source_workspace>\module4_qkv\hls
& "D:\2025.2\Vitis\bin\vitis-run.bat" --mode hls --tcl run_hls.tcl
```

已经通过的阶段：

```text
CSim PASS
CSynth completed
RTL generated
C/RTL cosim C TB testing PASS
C/RTL co-simulation file generation completed
```

真实尺寸 C post-check 输出：

```text
[tb] T=36 H=896 Q_OUT=896 K_OUT=128 V_OUT=128
[q] max_abs=1.335e-05 mean_abs=2.073e-07 -> PASS
[k] max_abs=7.629e-06 mean_abs=1.778e-07 -> PASS
[v] max_abs=1.043e-07 mean_abs=1.032e-08 -> PASS
RESULT: PASS
```

综合报告中的当前性能估计：

```text
Estimated Fmax: 38.86 MHz
```

完整 `T=36` RTL cosim 结果：

```text
Out of memory on request for a fresh 8388608 bytes
Total memory consumed so far :3151087784 bytes
ERROR: [COSIM 212-4] *** C/RTL co-simulation finished: FAIL ***
```

这个 FAIL 的含义：

- 不是 Python/C++/HLS CSim 数值错误。
- 不是 q/k/v mismatch。
- 是 XSIM 在完整尺寸 RTL simulation 的 AXI VIP/UVM 仿真阶段内存耗尽。
- 完整尺寸已经进入 RTL simulation，但没有跑到最终 RTL 输出对比结束。

结论：真实尺寸 HLS CSim、CSynth、RTL generation 已通过；完整 RTL cosim 受本机内存限制未完成。

## 9. 第八步：小尺寸 RTL CoSim 验证

为避免完整尺寸 `T=36,H=896` RTL cosim 内存过大，新增了小尺寸 RTL cosim smoke test。

使用的代码：

```text
module4_qkv/generate_small_qkv_bins.py
module4_qkv/hls/run_hls_small.tcl
module4_qkv/hls/qkv_kernel.hpp
module4_qkv/hls/qkv_kernel.cpp
module4_qkv/hls/qkv_tb.cpp
```

小尺寸配置：

```text
T = 2
H = 16
Q_OUT = 16
K_OUT = 8
V_OUT = 8
T_MAX = 4
```

`generate_small_qkv_bins.py` 做的事情：

- 生成确定性的随机输入和权重。
- 用同样的 linear 公式生成 `q/k/v_ref_fp32.bin`。
- 写出 HLS testbench 需要的所有 `.bin` 和 `dims.txt`。

生成数据命令：

```powershell
cd <source_workspace>\module4_qkv
..\.venv\Scripts\python.exe generate_small_qkv_bins.py --out-dir out_small
```

`run_hls_small.tcl` 做的事情：

- 使用独立工程 `qkv_proj_hls_small`。
- 使用同一个 `qkv_kernel.cpp` 和 `qkv_tb.cpp`。
- 通过编译宏把尺寸改成小尺寸。
- 使用小 depth，减少 RTL cosim 内存压力。
- 运行 `csim_design -> csynth_design -> cosim_design`。

关键宏：

```text
-DQKV_H=16
-DQKV_A=2
-DQKV_KVH=1
-DQKV_D=8
-DQKV_T_MAX=4
-DQKV_X_DEPTH=64
-DQKV_WQ_DEPTH=256
-DQKV_WK_DEPTH=128
-DQKV_WV_DEPTH=128
-DQKV_BQ_DEPTH=16
-DQKV_BK_DEPTH=8
-DQKV_BV_DEPTH=8
-DQKV_Q_DEPTH=64
-DQKV_K_DEPTH=32
-DQKV_V_DEPTH=32
```

运行小尺寸 RTL cosim：

```powershell
cd <source_workspace>\module4_qkv\hls
& "D:\2025.2\Vitis\bin\vitis-run.bat" --mode hls --tcl run_hls_small.tcl
```

实测结果：

```text
[tb] T=2 H=16 Q_OUT=16 K_OUT=8 V_OUT=8
[q] max_abs=2.980e-08 mean_abs=5.384e-09 -> PASS
[k] max_abs=2.980e-08 mean_abs=6.271e-09 -> PASS
[v] max_abs=1.490e-08 mean_abs=3.929e-09 -> PASS
RESULT: PASS
INFO: [COSIM 212-1000] *** C/RTL co-simulation finished: PASS ***
```

RTL cosim 报告：

```text
RTL     : Verilog
Status  : Pass
Latency : 4968 cycles
```

耗时和内存：

```text
cosim_design elapsed time: 00:12:38
vitis-run total elapsed time: 0h 14m 11s
xsimkernel peak memory: 164680 KB
```

结论：小尺寸 RTL cosim 完整 PASS，证明 HLS kernel 的 RTL 生成、AXI 接口、testbench、depth 设置、C/RTL post-check 流程是可工作的。

## 10. 当前如何保证 FPGA 部分代码正确

当前不是只靠一次仿真判断正确，而是分层验证：

1. Python reference 与 golden trace 对齐。
2. C++ reference 与 Python fp32 reference 对齐。
3. HLS kernel CSim 与 Python fp32 reference 对齐。
4. Vitis HLS CSynth 可完成，RTL 可生成。
5. 小尺寸 RTL CoSim 完整 PASS，证明 RTL 接口和控制流程可用。
6. 完整尺寸 CoSim 已进入 RTL simulation，失败点是 XSIM 内存耗尽，不是数值 mismatch。

这条链路可以表示为：

```text
model.safetensors
  -> export_qkv_weights.py
  -> qkv_reference.py
  -> out/*.bin + q/k/v_ref_fp32.bin
  -> qkv_reference.cpp
  -> compare_py_cpp.py
  -> hls/qkv_kernel.cpp
  -> hls/qkv_tb.cpp
  -> run_hls.tcl / run_hls_small.tcl
  -> CSim / CSynth / RTL CoSim
```

当前已通过的验证：

```text
Python vs golden trace       PASS
C++ vs Python fp32           PASS
HLS CSim vs Python fp32      PASS
Vitis CSynth / RTL generation PASS
Small RTL CoSim              PASS
Full RTL CoSim               FAIL due to XSIM memory exhaustion
```

## 11. 推荐后续实验流程

日常快速验证真实数据正确性：

```powershell
cd <source_workspace>\module4_qkv
mingw32-make py-real WEIGHTS=layer0_qkv
mingw32-make cpp compare
mingw32-make hls-csim
```

验证 HLS 综合：

```powershell
cd <source_workspace>\module4_qkv\hls
& "D:\2025.2\Vitis\bin\vitis-run.bat" --mode hls --tcl run_hls.tcl
```

验证 RTL CoSim 流程：

```powershell
cd <source_workspace>\module4_qkv
..\.venv\Scripts\python.exe generate_small_qkv_bins.py --out-dir out_small
cd hls
& "D:\2025.2\Vitis\bin\vitis-run.bat" --mode hls --tcl run_hls_small.tcl
```

## 12. 当前结论

`module4_qkv` 已经建立了一个可复现的 QKV FPGA/HLS 验证闭环。真实尺寸下，算法级和 HLS C 级验证都已经通过；Vitis HLS 可以完成综合和 RTL 生成；小尺寸 RTL cosim 已完整 PASS。完整 `T=36` RTL cosim 当前受本机 XSIM 内存限制失败，因此不应理解为 FPGA 算法错误，而应理解为仿真资源不足。

## 13. Vitis HLS 2021.1 重新验证

2026-07-10 将验证工具从 Vitis 2025.2 切换为本机新安装的 Vitis HLS/Vivado 2021.1，并重新执行了真实尺寸综合和小尺寸 RTL CoSim。

工具路径和版本：

```text
D:\Vitis_HLS\2021.1\bin\vitis_hls.bat
Vitis HLS 2021.1, Build 3247384

D:\Vivado\2021.1\bin\vivado.bat
Vivado 2021.1, Build 3247384
```

为防止 2021.1 覆盖 2025.2 生成的工程，增加了两个独立脚本：

```text
hls/run_hls_2021.tcl
hls/run_hls_small_2021.tcl
```

### 13.1 真实尺寸 CSim 和 CSynth

运行命令：

```powershell
cd <source_workspace>\module4_qkv\hls
& "D:\Vitis_HLS\2021.1\bin\vitis_hls.bat" -f run_hls_2021.tcl
```

输入尺寸：

```text
T=36 H=896 Q_OUT=896 K_OUT=128 V_OUT=128
```

CSim 实测结果：

```text
[q] max_abs=1.335e-05 mean_abs=2.073e-07 -> PASS
[k] max_abs=7.629e-06 mean_abs=1.778e-07 -> PASS
[v] max_abs=1.043e-07 mean_abs=1.032e-08 -> PASS
RESULT: PASS
CSim done with 0 errors
```

CSynth 实测结果：

```text
Target device: xczu5ev-fbvb900-2-i
Target clock: 4.00 ns
Estimated clock: 2.920 ns
CSynth completed
Verilog/VHDL RTL generated
```

资源估计：

```text
BRAM_18K: 70 / 288  (24%)
DSP:       5 / 1248
FF:     7993 / 234240 (3%)
LUT:    8099 / 117120 (6%)
URAM:      0 / 64
```

注意：

- 2021.1 报告的 estimated clock 为 `2.920 ns`，约等于 `342.47 MHz`。
- 但 `mac_loop` 的 fp32 累加存在 loop-carried dependency，日志明确显示 `II=1` 未满足。
- 因此 estimated clock 只代表组合路径时序估计，不能理解为每周期都能完成一次 fp32 MAC，也不能直接作为端到端吞吐率。
- 真实尺寸报告中的 latency 上限按运行时 `T` 的范围进行估计，不等同于固定 `T=36` 的实测 RTL latency。

真实尺寸报告位置：

```text
hls/qkv_proj_hls_2021/sol_full_2021/syn/report/qkv_proj_csynth.rpt
```

### 13.2 小尺寸完整 RTL CoSim

运行命令：

```powershell
cd <source_workspace>\module4_qkv\hls
& "D:\Vitis_HLS\2021.1\bin\vitis_hls.bat" -f run_hls_small_2021.tcl
```

输入尺寸：

```text
T=2 H=16 Q_OUT=16 K_OUT=8 V_OUT=8
```

RTL simulation 进度：

```text
RTL Simulation : 0 / 1 [0.00%]
RTL Simulation : 1 / 1 [100.00%]
```

C post-check：

```text
[q] max_abs=2.980e-08 mean_abs=5.384e-09 -> PASS
[k] max_abs=2.980e-08 mean_abs=6.271e-09 -> PASS
[v] max_abs=1.490e-08 mean_abs=3.929e-09 -> PASS
RESULT: PASS
INFO: [COSIM 212-1000] *** C/RTL co-simulation finished: PASS ***
```

CoSim 报告：

```text
Simulation tool: xsim
RTL: Verilog
Status: Pass
Latency: 8559 cycles
```

耗时：

```text
cosim_design elapsed time: 321.416 seconds
total elapsed time: 357.421 seconds
```

报告位置：

```text
hls/qkv_proj_hls_small_2021/sol_small_2021/sim/report/qkv_proj_cosim.rpt
```

### 13.3 2021.1 复验结论

```text
Vitis HLS 2021.1 启动与器件识别       PASS
真实尺寸 CSim                         PASS
真实尺寸 CSynth                       PASS
真实尺寸 RTL generation               PASS
小尺寸 CSim                           PASS
小尺寸 CSynth                         PASS
小尺寸 Verilog RTL CoSim              PASS
```

这说明当前 QKV 源码兼容 Vitis HLS 2021.1，算法结果、HLS 综合、AXI 接口和小尺寸 RTL CoSim 链路均可正常工作。

## 14. xc7z100 AXI VIP 功能仿真复现

2026-07-14 按 `doc/VIVADO_AXI_VIP_SIM.md` 的思路，将 QKV 重新定向到
Zynq-7000 `xc7z100-ffg900-2`，并完成独立于 HLS CoSim 的 Vivado
AXI VIP 功能仿真。目标是验证软件可见寄存器、四个 AXI master、
共享 memory model 和实际 q/k/v 数据计算的完整链路。

### 14.1 HLS 控制接口显式化

`hls/qkv_kernel.cpp` 为全部 pointer 参数增加了显式
`s_axilite bundle=control` pragma：

```cpp
#pragma HLS INTERFACE s_axilite port = x  bundle = control
#pragma HLS INTERFACE s_axilite port = Wq bundle = control
// bq/Wk/bk/Wv/bv/q/k/v 同样显式映射
#pragma HLS INTERFACE s_axilite port = T  bundle = control
#pragma HLS INTERFACE s_axilite port = return bundle = control
```

大数组仍通过四个 AXI4 master 访问：

```text
m_axi_gmem0: x
m_axi_gmem1: Wq/Wk/Wv
m_axi_gmem2: bq/bk/bv
m_axi_gmem3: q/k/v
```

这样 pointer 既有 AXI master 数据通道，也有明确的软件可写地址寄存器，
不再依赖 HLS `flow_target` 的隐式控制映射。

### 14.2 xc7z100 HLS 工程与 IP 导出

新增文件：

```text
hls/run_hls_z7_small_2021.tcl
hls/run_hls_z7_full_2021.tcl
hls/export_ip_z7_small_2021.tcl
hls/export_ip_z7_full_2021.tcl
hls/export_ip_z7_2021.ps1
```

两套 solution 均使用：

```text
Vitis HLS 2021.1
Vivado IP flow target
Target device: xc7z100-ffg900-2
Target clock: 10 ns
m_axi_max_widen_bitwidth: 64
```

实际导出的四个 AXI data width 都是 32 bit；`64` 是允许的最大自动拓宽宽度，
不是强制宽度。32-bit master 可以由 SmartConnect 接到 Zynq-7000 数据通路。

小尺寸运行命令：

```powershell
cd <source_workspace>\module4_qkv\hls
& "D:\Vitis_HLS\2021.1\bin\vitis_hls.bat" -f run_hls_z7_small_2021.tcl
```

实测结果：

```text
Product family: zynq
Target device: xc7z100-ffg900-2
CSim: PASS
CSynth: PASS
Verilog RTL CoSim: Pass
Latency: 6191 cycles
q max_abs: 2.980e-08
k max_abs: 2.980e-08
v max_abs: 1.490e-08
```

真实尺寸运行命令：

```powershell
& "D:\Vitis_HLS\2021.1\bin\vitis_hls.bat" -f run_hls_z7_full_2021.tcl
```

实测结果：

```text
T=36 H=896 Q_OUT=896 K_OUT=128 V_OUT=128
CSim: PASS
CSynth: PASS
Estimated clock: 7.300 ns
BRAM_18K: 16
DSP: 5
FF: 5135
LUT: 6410
```

导出命令：

```powershell
.\export_ip_z7_2021.ps1 -Profile small
.\export_ip_z7_2021.ps1 -Profile full
```

脚本会自动修复 Vivado 2021.1 的日期型 `core_revision` 整数溢出，并同时保留
ZIP 和已解压 IP repository：

```text
hls/export_z7_small_2021/qkv_proj_z7_small_ip.zip
hls/export_z7_small_2021/qkv_proj_ip/component.xml
hls/export_z7_full_2021/qkv_proj_z7_full_ip.zip
hls/export_z7_full_2021/qkv_proj_ip/component.xml
```

两份 `component.xml` 均确认：

```text
supportedFamilies: zynq
s_axi_control
m_axi_gmem0
m_axi_gmem1
m_axi_gmem2
m_axi_gmem3
ap_clk
ap_rst_n
interrupt
```

### 14.3 控制寄存器

小尺寸和真实尺寸 IP 使用相同寄存器布局：

```text
0x00 AP_CTRL
0x04 GIE
0x08 IER
0x0c ISR
0x10 x   (64-bit pointer)
0x1c Wq  (64-bit pointer)
0x28 bq  (64-bit pointer)
0x34 Wk  (64-bit pointer)
0x40 bk  (64-bit pointer)
0x4c Wv  (64-bit pointer)
0x58 bv  (64-bit pointer)
0x64 q   (64-bit pointer)
0x70 k   (64-bit pointer)
0x7c v   (64-bit pointer)
0x88 T   (32-bit)
```

`AP_CTRL` bit 0 为 `ap_start`，bit 1 为 `ap_done`。

### 14.4 Vivado Block Design

可复现源码：

```text
vivado_axi_vip/create_project.tcl
vivado_axi_vip/tb_qkv_axi_vip.sv
vivado_axi_vip/run_sim.tcl
```

生成的短路径工程：

```text
D:\FPGA_PRO\qkv_axi_vip_small
D:\FPGA_PRO\qkv_axi_vip_full
```

拓扑：

```text
AXI VIP control master -> qkv_0/s_axi_control

qkv_0/m_axi_gmem0 --+
qkv_0/m_axi_gmem1 --+
qkv_0/m_axi_gmem2 --+-> SmartConnect 5-to-1 -> AXI VIP slave memory
qkv_0/m_axi_gmem3 --+
AXI VIP memory master-+
```

所有 data master 都显式创建相同的 16 MiB address segment：

```tcl
create_bd_addr_seg -range 0x01000000 -offset 0x00000000 \
    <master_address_space> <axi_vip_slave_segment> SEG_axi_vip_ddr_Reg
```

这里不能只使用无参数 `assign_bd_address`。AXI VIP 将 slave segment 标记为
`register`，HLS 将 `m_axi` address space 标记为 `memory`；Vivado 2021.1
会因为 metadata 不一致而自动排除 HLS route。直接
`create_bd_addr_seg` 后，四个 HLS master 和 preload master 都能访问同一个
memory model。

测试数据地址：

```text
x : 0x000000
Wq: 0x100000
bq: 0x500000
Wk: 0x600000
bk: 0x700000
Wv: 0x800000
bv: 0x900000
q : 0xA00000
k : 0xB00000
v : 0xC00000
```

### 14.5 小尺寸 AXI VIP RTL 仿真

创建工程：

```powershell
& "D:\Vivado\2021.1\bin\vivado.bat" -mode batch `
  -source "<source_workspace>\module4_qkv\vivado_axi_vip\create_project.tcl" `
  -tclargs small `
  "D:\FPGA_PRO\qkv_axi_vip_small" `
  "<source_workspace>\module4_qkv\hls\export_z7_small_2021\qkv_proj_ip" `
  "<source_workspace>\module4_qkv\vivado_axi_vip\tb_qkv_axi_vip.sv"
```

运行仿真：

```powershell
& "D:\Vivado\2021.1\bin\vivado.bat" -mode batch `
  -source "<source_workspace>\module4_qkv\vivado_axi_vip\run_sim.tcl" `
  -tclargs "D:\FPGA_PRO\qkv_axi_vip_small\qkv_axi_vip_small.xpr"
```

testbench 执行顺序：

1. 启动 control master、memory master 和 slave memory agent。
2. 从 `out_small/*.bin` 逐字节读取 little-endian fp32。
3. 使用最多 256 beats 的 AXI burst 写入 memory。
4. 启动前读回 `x` 并做 bit-exact preload 检查。
5. 写入 10 个 pointer、`T` 和 `ap_start`。
6. 轮询 `ap_done`。
7. AXI 读回 q/k/v，并与 fp32 reference 比较。

实测结果：

```text
[preload_x] max_abs=0.000000e+00 -> PASS
[ctrl] ap_done after 382 polls
[q] max_abs=2.980232e-08 mean_abs=5.384209e-09 -> PASS
[k] max_abs=2.980232e-08 mean_abs=6.270966e-09 -> PASS
[v] max_abs=1.490116e-08 mean_abs=3.929017e-09 -> PASS
RESULT: PASS
Simulation finish time: 109435 ns
```

这次 PASS 比 HLS CoSim 多验证了以下内容：

- 导出 IP 能被目标为 `xc7z100` 的 Vivado 工程识别。
- `s_axi_control` 寄存器地址正确。
- 四个 HLS AXI master 可以经 SmartConnect 访问共享 memory。
- AXI burst preload/readback 和 fp32 little-endian 格式正确。
- 实际 RTL 输出与软件 reference 的 `max_abs` 均远小于 `1e-3`。

### 14.6 真实 T=36 AXI VIP 尝试和边界

真实尺寸工程已成功创建，BD Validate、RTL compile 和 XSIM elaboration 均通过。
仿真进入数据加载并完成：

```text
[load] out/x.bin -> 0x0 (32256 fp32 words)
```

约运行 32 分钟后，XSIM 内核占用约 `4,391,504 KiB`（约 4.19 GiB），仍在加载
最大的 `Wq.bin`。按当时速度估计，完整数据加载还需约 1–2 小时，之后约
1.5 亿 RTL 周期计算可能需 10–20 小时。用户决定以已经通过的小尺寸端到端
仿真作为本阶段验证结果，因此手动终止真实尺寸 XSIM。

该结果应记录为：

```text
Full T=36 AXI VIP simulation: USER STOPPED / NOT RUN TO COMPLETION
BD validation: PASS
XSIM compile/elaboration: PASS
Input loading started: PASS
Full q/k/v numeric comparison: NOT AVAILABLE
```

它不是数值 FAIL，也不是接口 FAIL。真实尺寸算法正确性已经由 Python、
C++ 和 HLS CSim 验证；RTL 接口与计算链路由小尺寸 AXI VIP 仿真验证。

### 14.7 xc7z100 复现结论

```text
xc7z100 small CSim/CSynth/CoSim         PASS
xc7z100 full CSim/CSynth/RTL export    PASS
small/full IP supported family zynq    PASS
Vivado Block Design Validate           PASS
small AXI VIP preload/readback         PASS
small AXI VIP AP_START/AP_DONE          PASS
small AXI VIP q/k/v numeric compare    PASS
full AXI VIP numeric compare           NOT COMPLETED (user stopped)
```

## 15. 四输出通道并行加速（与 Module 10 同策略）

### 15.1 改动

`linear_layer` 改为 `out += 4`，每个输入值并行更新 `acc0..acc3`，再分别加 bias。
每个输出通道内 MAC 顺序不变；宏 `QKV_OUT_PAR=4`，并对 `Q/K/V_OUT` 做可整除断言。

HLS 工程改为短名以规避 Windows 260 路径限制：

```text
full:  m4f / f
small: m4s / s
```

### 15.2 验证

```text
g++ HLS CSim (T=36 real):     PASS  q/k/v max_abs 与优化前一致
Vitis full CSim + CSynth:     PASS
small CSim + CSynth + CoSim:  PASS  latency 2757 cycles
full IP export (revision patch): PASS
  -> hls/export_z7_full_2021/qkv_proj_z7_full_ip.zip
```

### 15.3 延迟对比（xc7z100）

```text
Full max latency:  621,210,248 -> 155,648,648   (~3.99x)
Small RTL latency:       6,191 ->       2,757   (~2.25x)
DSP:                         5 ->           7
```
