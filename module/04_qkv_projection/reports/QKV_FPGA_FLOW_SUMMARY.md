# Module 4 QKV 转 FPGA 流程总结

## 1. 当前目标

本阶段目标是复刻 Qwen2.5-0.5B-Instruct 中第 0 层 Q/K/V Linear Projection 的 FPGA/HLS 转换流程，建立一个从真实模型权重到 HLS kernel 的最小可验证闭环。

对应数学：

```text
q = x @ Wq^T + bq    x:[T,896]  Wq:[896,896]  -> q:[T,896]
k = x @ Wk^T + bk               Wk:[128,896]  -> k:[T,128]
v = x @ Wv^T + bv               Wv:[128,896]  -> v:[T,128]
```

当前 prefill 测试输入：

```text
T = 36
H = 896
Q_OUT = 896
K_OUT = 128
V_OUT = 128
```

## 2. 模型与权重

实际模型权重文件已确认存在：

```text
<source_workspace>\models\Qwen2.5-0.5B-Instruct\model.safetensors
```

检查结果：

```text
file size    ~= 988 MB
tensor count = 290
```

已确认存在第 0 层 Q/K/V 权重：

```text
model.layers.0.self_attn.q_proj.weight
model.layers.0.self_attn.q_proj.bias
model.layers.0.self_attn.k_proj.weight
model.layers.0.self_attn.k_proj.bias
model.layers.0.self_attn.v_proj.weight
model.layers.0.self_attn.v_proj.bias
```

已导出到：

```text
<source_workspace>\module4_qkv\layer0_qkv
```

导出命令：

```powershell
cd <source_workspace>\module4_qkv
..\.venv\Scripts\python.exe export_qkv_weights.py `
  <source_workspace>\models\Qwen2.5-0.5B-Instruct `
  --layer 0 `
  --out-dir layer0_qkv
```

导出文件：

```text
q_proj.weight.npy
q_proj.bias.npy
k_proj.weight.npy
k_proj.bias.npy
v_proj.weight.npy
v_proj.bias.npy
```



## 3. Python Reference 对齐

真实权重 Python reference 命令：

```powershell
mingw32-make py-real WEIGHTS=layer0_qkv
```

结果：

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

结论：

- Python reference 已使用真实 Qwen2.5 layer0 Q/K/V 权重。
- 输出与 golden trace 基本对齐。
- `q` 的最大误差 `0.00390625` 属于 fp16 量化/舍入范围内。



## 4. C++ Reference 对齐

C++ reference 与 Python fp32 对齐命令：

```powershell
mingw32-make cpp compare
```

结果：

```text
[dims] T=36 H=896 Q_OUT=896 K_OUT=128 V_OUT=128
[out] wrote q/k/v_cpp_fp32.bin to out/
[q] max_abs=1.335e-05 mean_abs=2.073e-07 -> PASS
[k] max_abs=7.629e-06 mean_abs=1.778e-07 -> PASS
[v] max_abs=1.043e-07 mean_abs=1.032e-08 -> PASS
RESULT: PASS
```

结论：

- C++ reference 已与 Python fp32 reference 对齐。
- 该 C++ 实现可以作为 HLS kernel 的软件基准。



## 5. Windows Makefile 修复

已修复 `module4_qkv/Makefile` 的 Windows 兼容问题。

修复内容：

- Windows 下生成 `.exe` 可执行文件。
- 用 `.\qkv_cpp.exe` / `.\qkv_tb.exe` 运行，避免 `./xxx` 在 `cmd` 下失败。
- 自动优先使用仓库虚拟环境：

```text
../.venv/Scripts/python.exe
```

当前可直接运行：

```powershell
mingw32-make
mingw32-make hls-csim
```

验证结果：

```text
mingw32-make       -> RESULT: PASS
mingw32-make hls-csim -> RESULT: PASS
```



## 6. HLS 当前状态

HLS 脚本：

```text
<source_workspace>\module4_qkv\hls\run_hls.tcl
```

当前目标器件：

```tcl
set_part {xczu5ev-fbvb900-2-i}
```

原因：

- 本机 Vitis/Vivado 2025.2 未安装 U280 (`xcu280*`) 器件支持。
- 已安装器件中可用 `xczu5ev-fbvb900-2-i` 做本地 HLS 实验。

运行命令：

```powershell
cd <source_workspace>\module4_qkv\hls
& "D:\2025.2\Vitis\bin\vitis-run.bat" --mode hls --tcl run_hls.tcl
```

已通过：

```text
CSim PASS
CSynth completed
RTL generated
C/RTL cosim C TB testing PASS
C/RTL co-simulation file generation completed
```

完整 `T=36` RTL cosim 实测结果：

```text
// RTL Simulation : 0 / 1 [0.00%] @ "110000"
Out of memory on request for a fresh 8388608 bytes
Total memory consumed so far :3151087784 bytes
Command failed: Simulator command interrupted.
Simulation engine not responding
ERROR: [COSIM 212-4] *** C/RTL co-simulation finished: FAIL ***
```

本次完整 cosim 耗时：

```text
cosim_design elapsed time: 00:49:34
vitis-run total elapsed time: 3045.38 seconds
```

结论：完整 `T=36` RTL cosim 已经验证到 RTL simulation 阶段，但 XSIM 在 AXI VIP/UVM 仿真中内存耗尽失败；当前失败原因是仿真资源不足，不是 C testbench 数值不一致。

关键输出：

```text
[tb] T=36 H=896 Q_OUT=896 K_OUT=128 V_OUT=128
[q] max_abs=1.335e-05 mean_abs=2.073e-07 -> PASS
[k] max_abs=7.629e-06 mean_abs=1.778e-07 -> PASS
[v] max_abs=1.043e-07 mean_abs=1.032e-08 -> PASS
RESULT: PASS
```

综合结果：

```text
Estimated Fmax: 38.86 MHz
```



## 7. 当前主要问题



### 7.1 RTL cosim 内存耗尽

完整 `T=36` 的 RTL cosim 会进入：

```text
Starting XSIM ...
Analyzing SystemVerilog file ...
```

之后 XSIM/UVM/AXI VIP 仿真阶段耗时很长。本次完整等待后，XSIM 在 RTL simulation 阶段内存耗尽：

```text
Out of memory on request for a fresh 8388608 bytes
Total memory consumed so far :3151087784 bytes
```

结论：

- 当前不是 CSim 或 C/RTL 测试向量错误。
- 当前不是 RTL 数值 mismatch；仿真未跑到最终输出对比阶段。
- 主要瓶颈是 RTL cosim 仿真规模、AXI VIP/UVM 开销和本机可用内存。
- 日常实验不建议每次都跑完整 cosim。

### 7.2 小尺寸 RTL cosim 已通过

为验证 RTL/cosim 流程本身，已增加小尺寸 smoke-test 配置：

```text
T = 2
H = 16
Q_OUT = 16
K_OUT = 8
V_OUT = 8
T_MAX = 4
```

生成小尺寸测试数据：

```powershell
cd <source_workspace>\module4_qkv
..\.venv\Scripts\python.exe generate_small_qkv_bins.py --out-dir out_small
```

运行小尺寸 HLS cosim：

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

RTL simulation 进度：

```text
// RTL Simulation : 0 / 1 [0.00%] @ "110000"
// RTL Simulation : 1 / 1 [100.00%] @ "20270000"
```

耗时和内存：

```text
cosim_design elapsed time: 00:12:38
vitis-run total elapsed time: 0h 14m 11s
xsimkernel peak memory: 164680 KB
```

结论：

- 小尺寸 RTL cosim 已完整 PASS。
- 这证明当前 HLS kernel 的 RTL 生成、AXI 接口、testbench、depth 设置、C post-check 流程是可工作的。
- 完整尺寸失败主要来自仿真规模和内存压力，而不是 cosim 流程本身失效。



### 7.3 时钟目标不满足

HLS 报告：

```text
Estimated clock period (25.733 ns) exceeds the target 4.000 ns
Estimated Fmax: 38.86 MHz
```

根因：

- 当前 kernel 使用 fp32 MAC。
- `mac_loop` 中 fp32 accumulator 存在循环依赖。
- 目标时钟 4 ns / 250 MHz 对当前 fp32 串行累加结构过激。

结论：

- 当前实现适合作为 correctness-first bring-up。
- 还不是性能优化版本。



## 8. 建议的后续实验流程



### 快速 correctness flow

日常开发建议先跑：

```powershell
cd <source_workspace>\module4_qkv
mingw32-make py-real WEIGHTS=layer0_qkv
mingw32-make cpp compare
mingw32-make hls-csim
```

确认 Python/C++/HLS CSim 都 PASS 后，再进入 HLS。

### HLS synthesis flow

建议日常先跑到 `csynth_design`，不默认跑完整 cosim：

```tcl
csim_design -argv $bin_dir
csynth_design
```

如果确实需要 RTL cosim，再单独打开：

```tcl
cosim_design -argv $bin_dir
```

### Small RTL cosim flow

需要验证 RTL/cosim 流程时，建议先跑小尺寸：

```powershell
cd <source_workspace>\module4_qkv
..\.venv\Scripts\python.exe generate_small_qkv_bins.py --out-dir out_small
cd hls
& "D:\2025.2\Vitis\bin\vitis-run.bat" --mode hls --tcl run_hls_small.tcl
```

这个流程已经实测 PASS，比完整 `T=36` RTL cosim 更适合日常验证。



### 性能优化方向

后续可考虑：

1. 将 fp32 改为 fixed-point 或 fp16/bfloat16 近似路径。
2. 对 `mac_loop` 做分块累加，降低 fp32 accumulator loop-carried dependency。
3. 增加片上 buffer，提高权重复用，减少 AXI 访问。
4. 拆分 Q/K/V kernel 或为 Q、K/V 采用不同并行度。
5. 放宽时钟目标，例如从 4 ns 改为 10 ns 或 20 ns，用于早期综合验证。



## 9. 当前结论

当前已经完成一个可复刻的 Module 4 QKV FPGA/HLS 最小闭环：

```text
model.safetensors
  -> export_qkv_weights.py
  -> qkv_reference.py
  -> qkv_reference.cpp
  -> hls/qkv_kernel.cpp + hls/qkv_tb.cpp
  -> Vitis HLS CSim
  -> Vitis HLS CSynth
  -> RTL generation
```

已经确认：

- 真实 layer0 Q/K/V 权重可导出。
- Python reference 与 golden trace 对齐。
- C++ reference 与 Python fp32 对齐。
- HLS CSim 通过。
- HLS 综合和 RTL 生成可完成。
- 小尺寸 RTL cosim 已 PASS。

完整 RTL cosim 实测结论：

- 完整 `T=36` RTL cosim 已运行到 XSIM RTL simulation。
- 最终结果为 FAIL，失败原因是 XSIM 内存耗尽，不是 q/k/v 数值 mismatch。

下一步建议：

- 将 `run_hls.tcl` 改为默认跳过 cosim，提高迭代速度。
- 另建小规模 cosim-only kernel 或 reduced shape 配置，专门验证 RTL cosim 流程。
- 如必须跑完整 `T=36` RTL cosim，建议换更大内存机器，或减少 AXI VIP/UVM 仿真负担。
- 开始进行数据类型和并行结构优化。

## 10. 2026-07-20：四输出并行（xc7z100）

已完成与 Module 10 同策略的 `OUT_PAR=4` 加速：真实尺寸 max latency
约 `3.99x`（`621M → 156M` cycles），小尺寸 RTL CoSim 约 `2.25x`
（`6191 → 2757`）。正确性与优化前一致；优化 IP 已重新导出到
`hls/export_z7_full_2021/qkv_proj_z7_full_ip.zip`。
