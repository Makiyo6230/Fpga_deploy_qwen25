# FPGA 调试测试日志

> 维护规则：每次修改 Vivado 工程、Vitis/PS runtime、Orin runtime，或做板端/模型级测试后，在本文件追加一条记录。记录包含测试目标、环境、改动、结果、问题和下一步。

## 2026-07-29

### 目标

- 将 `D:\master\yan\LLM\modules` 中尚未进入当前工程的 05 RoPE、08 QK softmax/attention IP 补齐到仓库 `module/` 目录，并加入当前 Vivado 工程 `D:\FPGA_PRO\rmsnorm_axu9egkv_gqa_lmhead`。
- 按已集成 RMSNorm/QKV/AttentionOut/ResidualAdd/SwiGLU/LMHead 的风格补齐 PS runtime 和 Orin runtime 入口。
- 检查并修复上一阶段集成后“单模块正常、组合推理错误”的已知工程级风险点。

### 完成项

- 补齐 `module/05_rope` 与 `module/08_qk_softmax`：
  - 增加 HLS 源码、testbench、HLS 脚本、导出的 `ip_repo`、reports、`manifest.yaml`。
  - README 更新为当前可集成接口说明。
- 新增 Vivado 批处理脚本 `tools/add_modules_05_08_to_current_vivado.tcl`，并已同步到工程目录执行：
  - 新增 `m5_rope_D64_0`，控制基址 `0xA0040000`。
  - 新增 `m8_attn_D64_0`，控制基址 `0xA0050000`。
  - 新增 RoPE `ap_start/status` AXI GPIO，基址 `0xA0060000`。
  - 新增 QK softmax `ap_start/status` AXI GPIO，基址 `0xA0070000`。
  - RoPE 固定维度输入：`B=1, T=1, A=14, K=2`。
  - QK softmax 固定维度输入：`B=1, T=1, K=2, G=7, CL=64`。
- 修复上一阶段地址不一致问题：
  - `tools/add_bf16_041011_swiglu_to_rms_kv_lmhead.tcl` 中 QKV/AttentionOut/Add 基址改回当前 BD/Vitis 使用的 `0xA0030000`、`0xA0010000`、`0xA0020000`。
- 修复 05/08 HLS IP `ap_start` 未由 AXI-Lite 控制的问题：
  - 两个 IP 的裸 `ap_start` 改由 AXI GPIO 脉冲控制。
  - `ap_done/ap_idle/ap_ready` 接入 GPIO2 状态输入，PS runtime 轮询完成。
- PS runtime 补齐：
  - `fpga_platform_config.h` 增加 RoPE/QK softmax/GPIO 基址。
  - `op_rope.c` 写入 RoPE HLS 地址寄存器并通过 GPIO 启动/等待。
  - `op_qk_softmax.c` 增加 `op_qk_softmax_attention_run`，写入 Q/K/V/输出地址并通过 GPIO 启动/等待。
  - `fpga_runtime.c` 增加 `FPGA_OP_RUN_ROPE`、`FPGA_OP_RUN_QK_SOFTMAX` 请求解析和响应打包。
  - 已同步到 Vitis 工程 `D:\FPGA_PRO\llme_workspace\qwen25_hw\src`。
- Orin runtime 补齐：
  - `protocol.py` 增加 RoPE/QK softmax payload 和 response 打包/解包。
  - `fpga_runtime_client.py` 增加 `run_rope_raw`、`run_qk_softmax_raw`。
  - 新增 `rope_qk_backends.py`。
  - `qwen2_generate_fpga.py` 支持 `--fpga-modules rope,qk_softmax`，并在生成 metadata 中记录调用/回退统计。

### 验证结果

- Vivado 批处理集成：
  - 运行脚本：`D:\FPGA_PRO\rmsnorm_axu9egkv_gqa_lmhead\add_modules_05_08_to_current_vivado.tcl`
  - 结果：`ADD_MODULES_05_08_TO_CURRENT_VIVADO=PASS`
  - 已确认 RoPE/QK softmax 的 `ap_start` 分别连接到 AXI GPIO 输出，控制地址段已写入 BD。
- Orin runtime：
  - `python -m py_compile` 通过：`protocol.py`、`fpga_runtime_client.py`、`rope_qk_backends.py`、`qwen2_generate_fpga.py`。
  - RoPE/QK softmax payload 打包/响应解包 round-trip 通过。
- Vitis/PS runtime：
  - `D:\FPGA_PRO\llme_workspace\qwen25_hw\Debug` 下 `make all` 通过。
  - 输出 ELF：`qwen25_hw.elf`
  - size：`text=159587, data=7432, bss=459428141, dec=459595160`

### 当前风险与限制

- 尚未重新生成 bitstream，也未做板端真实 RoPE/QK softmax 单模块 TCP 测试。
- 08 QK softmax IP 当前 HLS 实现固定 `CL=64`，且没有 causal mask；Orin backend 仅在 `key_len == 64` 时尝试走 FPGA，其它长度自动回退 PyTorch，避免短 cache 因 padding 参与 softmax 导致数值错误。
- Vivado 日志仍有原工程 DDR/PS HP 地址空间重叠 critical warning，需要结合原设计判断是否可忽略；本次 05/08 集成未再出现 `ap_start` 绑常量导致无法启动的问题。

### 下一步

- 重新导出硬件/生成 bitstream 后，在板端依次测：
  - `--fpga-modules rope`
  - `--fpga-modules qk_softmax`
  - `--fpga-modules qkv,rope`
  - `--fpga-modules qkv,rope,qk_softmax`
- 对比每层 Q/K after RoPE、attention context、attention out、residual 的 max/mean error，优先定位组合推理错误首次放大的层与张量。

## 2026-07-29 Vivado GUI 打开工程时报 182 errors 排查

### 现象

- Vivado GUI Messages 显示大量 BD/IP 错误，包括：
  - `Could not find interface 'M06_AXI.MAX_BURST_LENGTH' on IP 'smartconnect_ctrl'`
  - `Could not find an IP with the given vlnv: xilinx.com:hls:m5_rope_D64:1.0`
  - `Failed to read Diagram <system_wrapper>`

### 结论

- 这些不是 182 个独立设计错误，而是 BD 打开阶段的级联报错。
- 主要触发点是 Vivado GUI 打开工程时没有先成功刷新新增 05/08 HLS IP repository，导致 `m5_rope_D64_0`/`m8_attn_D64_0` cell 无法实例化；后续 SmartConnect M06-M09 连接、参数传播、地址段加载随之报错。
- 仓库中的 `component.xml` 存在，VLNV 与 BD 一致：
  - `xilinx.com:hls:m5_rope_D64:1.0`
  - `xilinx.com:hls:m8_attn_D64:1.0`

### 处理

- 新增修复脚本：`tools/repair_current_vivado_0508_load.tcl`
- 脚本动作：
  - 重新登记 05/08 本地 IP repository。
  - `update_ip_catalog -rebuild`。
  - 打开 `system_wrapper.bd`。
  - 检查 05/08 IP、GPIO、SmartConnect cell 是否存在。
  - `validate_bd_design` 并保存 BD。

### 验证

- 已运行：
  - `D:\Xilinx\Vivado\2021.1\bin\vivado.bat -mode batch -source D:\master\yan\LLM\code\Fpga_deploy_qwen25-github\tools\repair_current_vivado_0508_load.tcl`
- 结果：
  - `IPDEF m5_rope_D64: xilinx.com:hls:m5_rope_D64:1.0`
  - `IPDEF m8_attn_D64: xilinx.com:hls:m8_attn_D64:1.0`
  - `Successfully read diagram <system_wrapper>`
  - `REPAIR_CURRENT_VIVADO_0508_LOAD=PASS`

### 后续操作

- 重新打开 Vivado GUI 后，如果 Messages 仍显示旧错误，先清空 Messages 或重启 Vivado；以最新 `vivado.log` 中的 `REPAIR_CURRENT_VIVADO_0508_LOAD=PASS` 为准。
- 后续若移动仓库或工程目录，需要先重新跑该 repair 脚本，让 Vivado 刷新本地 IP repository 绝对路径。

## 2026-07-31 qwen25_jxp m5/m8 统一接口并替换当前工程

### 目标

- 使用 `D:\master\yan\LLM\qwen25_jxp` 中新修改的 m5/m8，替换当前 Vivado 工程里上一阶段接入的 FP16/GPIO 版本。
- 将 m8 从 `attn_prefill`、`attn_decode` 两个实现合并为一个 HLS IP，统一 runtime 接口。

### 关键结论

- m8 原来拆成两个实现的原因：
  - prefill 是多 token causal attention，典型形状 `T=36, CL=36, causal=1`，需要三角 mask。
  - decode 是单 token attention，典型形状 `T=1, CL<=64, causal=0`，循环边界和 mask 逻辑不同。
  - 分拆有利于 HLS 单独优化时序和延迟，但会让 Vivado/PS/Orin runtime 多一套接口。
- 当前已按工程统一性改成一个实现 `qwen25_attn_bf16`，通过 `T/CL/causal` 选择 prefill/decode 行为。

### 改动

- 新增统一 m8 源码：
  - `D:\master\yan\LLM\qwen25_jxp\qwen25_attn\attn.h`
  - `D:\master\yan\LLM\qwen25_jxp\qwen25_attn\attn.cpp`
  - `D:\master\yan\LLM\qwen25_jxp\qwen25_attn\attn_test.cpp`
- 为 qwen25_jxp m5/m8 增加标准 AXI-Lite 控制：
  - `qwen25_rope_bf16`: `B/T`、所有 pointer、`return` 走 `s_axilite`。
  - `qwen25_attn_bf16`: `B/T/CL/causal`、所有 pointer、`return` 走 `s_axilite`。
- 新增 HLS 导出脚本：
  - `tools/hls_export_qwen25_jxp_0508.tcl`
  - 兼容 Vitis HLS 2021.1 在 2026 年生成过大 `core_revision` 的问题，自动改写为 `core_revision=1` 后重新打包 IP。
- 替换 Vivado 工程：
  - 新增 `qwen25_rope_bf16_0`，控制基址 `0xA0040000`。
  - 新增 `qwen25_attn_bf16_0`，控制基址 `0xA0050000`。
  - 删除旧 `m5_rope_D64_0`、`m8_attn_D64_0`、对应 AXI GPIO 和旧常量 cell。
  - 清理旧 `m0508`/GPIO/status 悬空 net，消除旧 net grounded 警告。
- Runtime 更新：
  - PS runtime 的 RoPE/QK attention 从 GPIO 启动改为标准 `AP_CTRL` 启动/轮询。
  - RoPE/QK attention wire dtype 改为 `bf16_le`。
  - QK attention 支持 `query_len=1..36`、`key_len=1..64`、`causal` 标志。
  - Orin backend 使用 BF16 打包/解包，并将 m8 输出从 HLS `[B,T,A,D]` 转回框架 `[B,A,T,D]`。

### 验证结果

- HLS CSim：
  - `qwen25_attn_bf16`: PASS
  - prefill weights mean/max: `0.002426 / 0.208984`
  - prefill output mean/max: `0.000616 / 0.033203`
  - decode weights mean/max: `0.002378 / 0.070801`
  - decode output mean/max: `0.000586 / 0.014442`
- HLS C-Synthesis/IP export：
  - `qwen25_rope_bf16`: PASS，latency 38233 cycles，资源约 BRAM 12、DSP 28、FF 16399、LUT 13255。
  - `qwen25_attn_bf16`: PASS，latency 6999177 cycles，资源约 BRAM 330、DSP 343、FF 48892、LUT 48426。
  - 风险：统一 m8 在 10ns 目标下 csynth 估算 timing slack 约 `-1.08ns`。
- Vivado BD 集成：
  - 运行 `tools/replace_modules_05_08_with_qwen25_jxp.tcl`
  - 结果：`REPLACE_MODULES_05_08_WITH_QWEN25_JXP=PASS`
  - 旧 `m0508` 接地警告已清理。
  - 剩余 critical warning 为原工程 KV DDR/PS DDR 相关地址空间重叠，不是本次 m5/m8 替换新增。
- Vitis platform/runtime：
  - `xsct platform generate` 成功刷新 BSP/export。
  - 注意：Vitis 2021.1 生成的 `xparameters.h` 仍把两个新 IP 控制地址写反：
    - `XPAR_QWEN25_ATTN_BF16_0_S_AXI_CONTROL_BASEADDR = 0xA0040000`
    - `XPAR_QWEN25_ROPE_BF16_0_S_AXI_CONTROL_BASEADDR = 0xA0050000`
  - Vivado BD、Vivado HWH、XSA 包内 `system_wrapper.hwh` 三处均确认真实地址为：
    - `qwen25_rope_bf16_0 = 0xA0040000`
    - `qwen25_attn_bf16_0 = 0xA0050000`
  - 已在 `ps_runtime/include/fpga_platform_config.h` 对新 `qwen25_*_bf16` IP 使用 HWH 真值兜底，避免 PS runtime 被错误 BSP 宏带偏；老 `m5_rope_D64/m8_attn_D64` 仍保留 `xparameters.h` 兼容路径。
  - 已同步 PS runtime 到 `D:\FPGA_PRO\llme_workspace\qwen25_hw\src`。
  - `make clean all` 成功生成 `qwen25_hw.elf`。
  - size：`text=158707, data=7432, bss=459428125, dec=459594264`。
  - 交叉编译器预处理验证最终 runtime 地址：
    - `FPGA_ROPE_BASEADDR = 0xA0040000U`
    - `FPGA_QK_SOFTMAX_BASEADDR = 0xA0050000U`
- Orin runtime：
  - `python -m py_compile` 已通过 `orin_runtime/rope_qk_backends.py` 及相关 runtime 文件。

### 当前风险与下一步

- 尚未重新生成 bitstream，也未做板端 TCP 单模块实测。
- 统一 m8 有明确 HLS 时序风险；若 bitstream 不收敛，优先优化 `qwen25_attn_bf16` 的 score/exp/output pipeline，或恢复 prefill/decode 分拆作为性能方案。
- 下一轮板端测试建议顺序：
  - `rope`
  - `qk_softmax` decode：`T=1, CL=1/8/64, causal=0`
  - `qk_softmax` prefill：`T=36, CL=36, causal=1`
  - `qkv,rope,qk_softmax`
