# FPGA 工程自动化与调试工具库 (tools/)

本目录汇集了 Vivado Block Design (BD) 装配维护脚本、板端算子冒烟测试脚本以及工程元数据校验工具。

---

## 目录索引与职责划分

### 1. Vivado Block Design (BD) 自动化构建与集成脚本 (`*.tcl`)
用于在 Vivado 中一键式装配、替换及连线修复各 HLS 硬件 IP 核：

| 脚本名称 | 适用阶段 | 主要功能说明 |
|---|---|---|
| `create_qwen25_rms_kv_lm_head_bd.tcl` | 初始建构 | 自动化创建包含 ZynqMP PS、RMSNorm、KV Cache 及 LM Head 的基础 Block Design |
| `add_modules_05_08_to_current_vivado.tcl` | 算子集成 | 将 Module 05 (RoPE) 与 Module 08 (QK Softmax) 挂载至当前 BD |
| `add_modules_04_10_11_to_rms_kv_lmhead.tcl` | 算子集成 | 挂载 Module 04 (QKV)、10 (Attn Out)、11 (Add) 算子 |
| `add_bf16_041011_swiglu_to_rms_kv_lmhead.tcl` | 全链路集成 | 将 BF16 版 04/10/11 与 SwiGLU MLP 完整接入顶层 AXI Interconnect |
| `add_lm_head_to_rmsnorm_axu9egkv_gqa.tcl` | 算子集成 | 独立追加 LM Head IP 到既有工程 |
| `replace_modules_05_08_with_qwen25_jxp.tcl` | IP 升级 | 使用更新版本的 RoPE 与 QK Softmax IP 替换旧实例 |
| `hls_export_qwen25_jxp_0508.tcl` | HLS 批处理 | 批量调用 Vitis HLS 导出 IP 并打包为 zip |
| `export_current_vivado_xsa.tcl` | 交付导出 | 在比特流生成后导出供 Vitis PS 使用的 `*.xsa` 硬件说明文件 |

### 2. Vivado 连线与时钟/复位修复脚本 (`repair_*.tcl`)
用于解决 Vivado 在 IP 升级与重构过程中出现的连线断开与 OOC 错误：

| 脚本名称 | 针对模块 | 修复内容 |
|---|---|---|
| `repair_current_vivado_0508_load.tcl` | RoPE / QK Softmax | 修复 AXI Master/Slave 接口映射与中断/时钟绑定 |
| `repair_swiglu_mlp_clock_reset.tcl` | SwiGLU MLP | 修复 SwiGLU IP 的 `ap_clk` 和同步复位 `ap_rst_n` 极性与时钟源 |
| `repair_ps_ooc_after_lm_head.tcl` | ZynqMP PS / LM Head | 修复 LM Head 接入后 PS 端 Out-of-Context (OOC) 综合时序与接口约束 |

### 3. 板端算子级冒烟测试与调试脚本 (`*.py`)
在完整 PS 调度器启动前，通过 Python 客户端直接验证单个硬件 IP 是否正常运转：

| 测试脚本 | 验证对象 | 执行方式示例 |
|---|---|---|
| `rmsnorm_runtime_smoke_test.py` | RMSNorm 算子 | `python tools/rmsnorm_runtime_smoke_test.py --host 192.168.8.190` |
| `test_runtime_rms_kv_gqa_chain.py` | RMSNorm + KV Cache 级联 | 验证归一化后写入 PL KV Cache 的连续正确性 |
| `test_runtime_swiglu_mlp.py` | SwiGLU MLP 算子 | 验证 36 行矩阵输入下的 FFN 前向计算结果与 PyTorch Golden 对齐 |
| `qwen_runtime_rpc_server.py` | 调试辅助 | 模拟板端 TCP Server 的本地仿真 RPC 服务端 |

### 4. 工程格式规范化工具
- `validate_ip_manifest.py`：遍历所有 `module/*/manifest.yaml`，检查 IP 名称、寄存器偏移、基地址与版本定义是否符合工程契约。
