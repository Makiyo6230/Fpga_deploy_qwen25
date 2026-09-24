# FPGA Qwen2.5 部署工程文档索引中心 (docs/)

本目录包含 Qwen2.5-0.5B 在 Zynq UltraScale+ (AXU9EGB) FPGA 上软硬件协同加速的全套设计规格书、架构白皮书、算子集成指南与调试日志。

---

## 文档分类索引

### 1. 系统架构与 PS 中心化调度设计 (Architecture & Scheduling)
指导系统从“Orin 算子服务器模式”向“PS 中心化端到端调度”演进的核心规格文档：

| 文档名称 | 重点内容 |
|---|---|
| [`PS_SINGLE_REQUEST_INFERENCE_SCHEDULER_IMPLEMENTATION.md`](file:///C:/Users/makiyo/Desktop/每日思考/Fpga_deploy_qwen25/docs/PS_SINGLE_REQUEST_INFERENCE_SCHEDULER_IMPLEMENTATION.md) | **【实施总纲】** 单请求推理调度器完整实施方案（28章全覆盖：地址规划、15步单层流水线、Prefill/Decode状态机、8个迭代批次） |
| [`FPGA PS 中心化推理调度设计与实现指导.md`](file:///C:/Users/makiyo/Desktop/每日思考/Fpga_deploy_qwen25/docs/FPGA%20PS%20%E4%B8%AD%E5%BF%83%E5%8C%96%E6%8E%A8%E7%90%86%E8%B0%83%E5%BA%A6%E8%AE%BE%E8%AE%A1%E4%B8%8E%E5%AE%9E%E7%8E%B0%E6%8C%87%E5%AF%BC.md) | 架构设计白皮书：借鉴 mini-SGLang 四个所有权原则（请求、KV生命周期、算子流水、Token Stream） |
| [`fpga_memory_implementation_plan.md`](file:///C:/Users/makiyo/Desktop/每日思考/Fpga_deploy_qwen25/docs/fpga_memory_implementation_plan.md) | DDR 内存物理空间布局、Linker 脚本隔离与权重静态分配策略 |
| [`现状分析与后续改进.md`](file:///C:/Users/makiyo/Desktop/每日思考/Fpga_deploy_qwen25/docs/%E7%8E%B0%E7%8A%B6%E5%88%86%E6%9E%90%E4%B8%8E%E5%90%8E%E7%BB%AD%E6%94%B9%E8%BF%9B.md) | 早期版本网络开销瓶颈、DDR 冲突风险与架构重构建议 |
| [`architecture.md`](file:///C:/Users/makiyo/Desktop/每日思考/Fpga_deploy_qwen25/docs/architecture.md) | 系统基础拓扑与接口约定草案 |

---

### 2. 硬件算子与模块集成规格书 (Operator Integration Specs)
记录各个 HLS IP 核与 Vivado Block Design 对接的接口契约与测试规范：

| 模块集成规格 | 针对硬件 IP | 核心验证与接口要点 |
|---|---|---|
| [`lm_head_integration.md`](file:///C:/Users/makiyo/Desktop/每日思考/Fpga_deploy_qwen25/docs/lm_head_integration.md) | Module 16: LM Head & Argmax | 151936 词表点积计算、Repetition Penalty 与 Argmax 硬件接口 |
| [`swiglu_mlp_integration.md`](file:///C:/Users/makiyo/Desktop/每日思考/Fpga_deploy_qwen25/docs/swiglu_mlp_integration.md) | Module 13: SwiGLU MLP | 36 行矩阵前向推理、SiLU LUT 查表与中间 FP32 转换 |
| [`kv_gqa_integration.md`](file:///C:/Users/makiyo/Desktop/每日思考/Fpga_deploy_qwen25/docs/kv_gqa_integration.md) | Module 06: PL DDR KV Cache | PL 侧独立 DDR 读写通道与 GQA 头复用约定 |
| [`rmsnorm_integration.md`](file:///C:/Users/makiyo/Desktop/每日思考/Fpga_deploy_qwen25/docs/rmsnorm_integration.md) | Module 03: RMSNorm | BF16 格式均方根归一化硬件加速 |
| [`modules_04_10_11_integration.md`](file:///C:/Users/makiyo/Desktop/每日思考/Fpga_deploy_qwen25/docs/modules_04_10_11_integration.md) | Module 04, 10, 11 | QKV Projection、Attention Out Proj 与 Residual Add 级联 |
| [`full_module_integration_bf16_041011_swiglu.md`](file:///C:/Users/makiyo/Desktop/每日思考/Fpga_deploy_qwen25/docs/full_module_integration_bf16_041011_swiglu.md) | 全链路级联 | BF16 统一格式下的全层算子协同联调规格 |
| [`ip_integration_contract.md`](file:///C:/Users/makiyo/Desktop/每日思考/Fpga_deploy_qwen25/docs/ip_integration_contract.md) | 统一 IP 契约 | 寄存器地址映射规则、AXI-Lite 偏移、状态控制标志位标准 |
| [`new_ip_module_guide.md`](file:///C:/Users/makiyo/Desktop/每日思考/Fpga_deploy_qwen25/docs/new_ip_module_guide.md) | 新算子开发指南 | 如何开发、导出并注册一个全新的 HLS 硬件算子 |
| [`qwen25_module_map.md`](file:///C:/Users/makiyo/Desktop/每日思考/Fpga_deploy_qwen25/docs/qwen25_module_map.md) | 算子矩阵映射表 | Qwen2.5 模型各计算层与硬件 IP 序号一一对应表 |

---

### 3. 部署、测试与数值对齐日志 (Debug & Deployment)

| 文档名称 | 重点内容 |
|---|---|
| [`deployment_and_programming.md`](file:///C:/Users/makiyo/Desktop/每日思考/Fpga_deploy_qwen25/docs/deployment_and_programming.md) | AXU9EGB 开发板烧录、JTAG 连接、Vitis 与串口终端配置指南 |
| [`fpga_debug_test_log.md`](file:///C:/Users/makiyo/Desktop/每日思考/Fpga_deploy_qwen25/docs/fpga_debug_test_log.md) | 历史上板联调测试记录与踩坑排查清单 |
| [`numerical_ablation_debug_plan.md`](file:///C:/Users/makiyo/Desktop/每日思考/Fpga_deploy_qwen25/docs/numerical_ablation_debug_plan.md) | 数值精度消融实验方案，逐层对比 PyTorch 与板端输出漂移 |

---

### 4. 阶段总结与会议报告 (Milestones & Slides)

| 文件 | 作用说明 |
|---|---|
| `20260804_Qwen25_FPGA_runtime_group_meeting.pptx` | 阶段汇报核心幻灯片（已精简并清理历史冗余备份） |
| `current_stage_summary_20260728.md` | 7月阶段性开发工作与里程碑总结 |
