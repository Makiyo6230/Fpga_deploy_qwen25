# 模块 13：SwiGLU MLP —— Vitis HLS 实现

Qwen2.5-0.5B-Instruct 的 SwiGLU MLP（`Qwen2.5-0.5B_FPGA模块拆分与验证指南.md` 里的模块 13）在
**XCZU9EG-2FFVB1156I**（Alinx AXU9EGB）上的 HLS 实现。

```
gate = x @ gate_proj.Wᵀ          [T, I]
up   = x @ up_proj.Wᵀ            [T, I]
mid  = silu(gate) * up           [T, I]
out  = mid @ down_proj.Wᵀ        [T, H]

T = 36（prefill 的 prompt 长度）   H = 896（hidden）   I = 4864（intermediate）
```

验证用例固定为 `00_prefill_full_prompt / layer_00_transformer_block`。

---

## 一、验证结果

对 golden trace 逐段比对，**全部通过**（容差取指南第 23 节的 `atol=rtol=1e-2`）：

| 阶段 | 对应 golden | max_abs | cosine | 结果 |
|---|---|---|---|---|
| gate | `mlp_gate_projection` | 1.93e-03 | 1.000000 | PASS |
| up | `mlp_up_projection` | 1.20e-03 | 1.000000 | PASS |
| silu | `mlp_silu_gate_activation` | 2.00e-03 | 1.000000 | PASS |
| mid | `mlp_silu_gate_times_up` | 5.71e-03 | 1.000000 | PASS |
| out | `mlp_module_output` | 9.78e-04 | 1.000000 | PASS |

`fail = 0`，即**没有任何一个元素超出容差**。

## 二、性能演进

时钟 10 ns（100 MHz），综合估计 7.300 ns，时序满足。

| 阶段 | 延迟 | 相对基线 | BRAM | DSP | 关键改动 |
|---|---|---|---|---|---|
| STEP 1 | 957,235,481（9.57 s） | 1× | 458 | 13 | AXI 接口 + 权重从 DDR 流式读 |
| STEP 2 | 29,823,129（0.298 s） | 32× | 529 | 165 | 消除 II 违规 + unroll/partition |
| STEP 3 | 17,349,913（0.173 s） | 55× | 755 | 165 | AXI 加宽到 512 bit + down 吞吐拉平 |
| STEP 4 | 16,775,799（0.168 s） | 57× | 777 | 165 | DDR 侧 fp16（流量 52→26 MB） |
| **精简版** | **16,211,575（0.162 秒）** | **59×** | **777** | **165** | 去掉调试输出端口 |

精简版最终资源：**BRAM 777/912，DSP 165/2520，FF 47689，LUT 52461**。

## 三、快速开始

### 本地验证（几秒，不需要 Vitis）

```powershell
powershell -ExecutionPolicy Bypass -File module/13_swiglu_mlp/hls/run_golden_check.ps1
```

编译 `src` + `tb` 并与 golden 逐段比对。若报执行策略错误：
`powershell -ExecutionPolicy Bypass -File .\run_golden_check.ps1`

### 重新生成数据

```powershell
python tools\make_activation_bins.py              # golden trace -> data/*.bin
python tools\export_mlp_weights_safetensors.py    # 模型权重 -> data/w_*.bin
python tools\gen_silu_lut.py                      # 重新生成 SiLU 查找表
```

换层验证时，权重和激活必须**一起换**：

```powershell
python tools\export_mlp_weights_safetensors.py --layer 5
python tools\make_activation_bins.py --trace ..\qwen25_0p5b_instruct_full_generation_trace\00_prefill_full_prompt\layer_05_transformer_block
```

### Vitis HLS

- Design Files：`src/swiglu_mlp.cpp`，Top Function 设为 `swiglu_mlp`
- Testbench Files：`tb/swiglu_mlp_tb.cpp`，CFLAGS 填 `-I<绝对路径>/src`
- Part：`xczu9eg-ffvb1156-2-i`，Clock：10 ns，Flow Target：**Vivado IP Flow**

## 四、文件说明

```
hls/
  src/
    swiglu_mlp.h        接口、fp16 转换、维度常量
    swiglu_mlp.cpp      实现（HLS 顶层）
    silu_lut.h          SiLU 查找表（自动生成，勿手改）
  tb/
    swiglu_mlp_tb.cpp   testbench，逐段比对 golden
  tools/
    make_activation_bins.py          .npy -> .bin
    export_mlp_weights_safetensors.py  从 safetensors 抽权重（无需 torch）
    export_mlp_weights.py            从 HF 模型抽权重（需 torch）
    gen_silu_lut.py                  生成 SiLU 查找表
  data/                 输入、golden、权重（.bin）
  run_golden_check.ps1  一键本地验证
```

### `DUMP_INTERMEDIATE` 编译开关

- **定义**（本地脚本默认）：暴露 gate/up/silu/mid 四路调试端口，可逐段比对
- **不定义**（综合默认）：只输出 `out`，少 4 个 AXI 端口，PS 只需配 5 个地址

代价对比：带调试输出 0.168 s / LUT 63411，精简版 0.162 s / LUT 52461。

## 五、硬件接口

```
m_axi_gmem0   x（输入，fp16）、out（输出，fp32）
m_axi_gmem1   w_gate（fp16，512-bit）
m_axi_gmem2   w_up  （fp16，512-bit）
m_axi_gmem3   w_down（fp16，512-bit）
s_axi_control AXI-Lite 控制
```

AXI-Lite 寄存器映射（地址均为 64 位）：

| 寄存器 | 地址 |
|---|---|
| `x` | 0x10 |
| `w_gate` | 0x1c |
| `w_up` | 0x28 |
| `w_down` | 0x34 |
| `out` | 0x40 |

HLS 生成的 PS 端驱动在 `<solution>/impl/misc/drivers/`。

**数据格式约定**（不匹配会直接算错）：

| 缓冲 | dtype | 形状 | 排布 |
|---|---|---|---|
| `x` | fp16 | [T, H] | 行主序 |
| `w_gate` / `w_up` | fp16 | [I, H] | 行主序，`w[j*H+k]` |
| `w_down` | fp16 | [H, I] | 行主序，`w[i*I+j]` |
| `out` | fp32 | [T, H] | 行主序 |

权重 fp16 需**把非规格化数刷成 0**（导出脚本已处理），与硬件 `h2f()` 行为一致。

## 六、已知问题

### `export_design` 打包 IP 失败（工具 bug，非设计问题）

```
ERROR: '2607211635' is an invalid argument. Please specify an integer value.
```

Vitis HLS 2021.1 用 `YYMMDDHHMM` 时间戳做 IP core revision，而 `2201010000`（2022 年元旦）
就已超过 int32 上限 `2147483647`，**该版本从 2022 年起就无法打包 IP**。

RTL 本身是完整的（33 个 Verilog 文件，位于 `<solution>/syn/verilog/`），可选方案：

1. 把 `syn/verilog/*.v` 直接加进 Vivado 工程，作为 RTL 模块例化；
2. 在 Vivado 里 `Tools → Create and Package New IP` 手动打包；
3. 打 Xilinx 对应的补丁，或改用较新版本的 Vitis。

### Vitis HLS 2021.1 的四个坑（已在代码注释中标注）

1. **pragma 不展开宏** —— `factor = UNROLL` 会报未定义标识符，只能写字面数字
2. **变量下标 + complete 分区** —— 读-改-写会让工具崩溃（`UNREACHABLE executed!`）
3. **`std::exp` / `expf` 综合崩溃** —— 因此 SiLU 用查表实现
4. **Vivado IP flow 不支持自动位宽加宽** —— `max_widen_bitwidth` 和 `config_interface` 都无效，只能手工改端口类型

> 前两个坑 csim 完全发现不了，**csim 通过 ≠ 能综合**。

## 七、后续可做的优化

当前 DSP 只用了 **165/2520（6.5%）**，算力仍有约 15 倍余量，但 **BRAM 777/912（85%）** 挡住了继续提并行度的路。

1. **转置 `down_proj` 消除 `mid_buf`** —— `mid_buf` 占 684 KB，是 BRAM 的绝对大头。把权重转置成 `[I, H]`，算出 `mid[t][j]` 后立即累加进 `out`，就不必整体缓存。预计 BRAM 降到 ~450，之后才谈得上提 `UNROLL`。
2. **定点/量化** —— 进一步压缩存储与 DSP 占用。届时应改用指南第 23 节的量化验收标准（看 cosine 和最终 token，不再强求 `fail=0`）。
3. **扩展覆盖面** —— 24 层串联、decode（T=1）路径。

> ⚠️ 关于 fp16 的一条经验：**低精度存储只在「数据读一次」的地方划算**。把片上缓冲也改成 fp16 曾让性能反而慢 3.3 倍——因为权重行每个元素要被 36 个 token 读、`x_buf` 每个元素要被 4864 个通道读，转换电路成了新瓶颈。所以转换只在**从 DDR 装载时做一次**，片上保持 fp32。
