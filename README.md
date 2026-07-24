# Fpga_deploy_qwen25

这是 Qwen2.5 在 Orin + Zynq UltraScale+ MPSoC 上进行 FPGA 部署的工程框架。

当前仓库是一个规范化脚手架，用来提前定义 Orin、Zynq PS、Zynq PL、HLS IP、通信协议和运行时调度之间的边界。后续各个 FPGA 算子模块完成后，可以按统一接口逐步接入。

## 目标

最终系统分工如下：

- Orin 运行 Qwen2.5 的高层推理流程。
- Zynq PS 接收 Orin 的请求，管理 DDR buffer，并调度 PL 里的多个 HLS IP。
- Zynq PL 放置 RMSNorm、Linear、RoPE、KV cache、GQA、Softmax、SwiGLU MLP、Add 以及后续融合算子。

## 目录结构

```text
Fpga_deploy_qwen25/
├── configs/              模型、内存和部署配置。
├── docs/                 架构说明和 IP 接入规范。
├── integration_tests/    端到端集成测试占位。
├── module/               多人协作的 FPGA 模块 PR 投递目录。
├── orin_runtime/         Orin 侧 Python 客户端。
├── pl_ips/               HLS IP 交付清单和接入规则。
├── ps_runtime/           Zynq PS 侧 bare-metal/lwIP runtime 框架。
│   ├── include/          C 公共头文件。
│   ├── platform/         板卡和 Vitis/Vivado 平台说明。
│   └── src/              runtime 和算子 wrapper 源码。
└── tools/                本地检查和生成工具。
```

## 接入路线

第一阶段保留当前 RMSNorm 单算子链路，但把它放到统一 runtime 接口后面。

第二阶段把已跑通的 KV cache update + GQA repeat 链路接入同一个 runtime server，
用于验证一块板上 RMSNorm 与 KV/GQA 的串联调度：

```text
run_rmsnorm()
run_linear()
run_qkv_projection()
run_rope()
run_kv_cache_update()
run_gqa_repeat()
run_qk_softmax()
run_attention_value()
run_attention_out_proj()
run_swiglu_mlp()
run_add()
```

完整模块拆分和文件映射见 `docs/qwen25_module_map.md`。

多人协作提交模块时，先把代码放到 `module/` 下对应子目录并提 PR。`module/` 是投递区，集成人确认接口后，再把内容整理进 `pl_ips/`、`ps_runtime/`、`orin_runtime/` 和 `integration_tests/`。

后续新增 IP 模块和维护通用 server 的流程见 `docs/new_ip_module_guide.md`。

部署、烧录和 PS 调用 PL IP 的关系见 `docs/deployment_and_programming.md`。

第三阶段实现 layer 级调度：

```text
run_qwen_layer(layer_id, hidden_in, hidden_out)
```

第四阶段再把稳定且高频的路径融合成更大的 PL IP 或 AXI-Stream 流水线。

## 当前状态

RMSNorm 与 KV/GQA 已接入通用 FPGA runtime 命令入口。默认协议为
`OFQWNRQ1/OFQWNRP1`：

- RMSNorm opcode: `RUN_RMSNORM`
- KV/GQA opcode: `RUN_KV_CACHE_UPDATE`

```text
python -m orin_runtime.qwen2_generate_fpga \
  --model-path /home/nvidia/models/Qwen2.5-0.5B-Instruct \
  --device cuda:0 \
  --dtype float16 \
  --fpga-host 192.168.1.10 \
  --fpga-port 50052 \
  --fpga-modules rmsnorm,kv_gqa \
  --prefill-chunk-size 36 \
  --fpga-ping
```

板端需要运行 `ps_runtime/qwen_runtime_server/` 对应的 Vitis lwIP app。该 server
使用通用协议和同一个 TCP 端口，`echo.c` 负责协议解析和 opcode 分发，
`op_rmsnorm_legacy.*` 与 `op_kv_gqa_ddr.*` 分别负责调用现有
`rmsnorm_layer0_prefill` HLS IP 与 `qwen_kv_gqa_ddr` HLS IP。

当前限制：

- RMSNorm: `row_count <= 36`、`hidden_size = 896`、BF16 输入输出。
- KV/GQA: `layers = 24`、`kv_heads = 2`、`q_heads = 14`、`head_dim = 64`、单次更新 `token_count <= 64`、`max_seq = 2048`。

若 prompt 超过 36 token，可先加 `--prefill-chunk-size 36`。

如果临时启动的是旧 raw RMSNorm server，则 Orin 侧加：

```text
--fpga-runtime-protocol raw-rmsnorm
```

如果临时启动的是旧 raw KV/GQA server，则 Orin 侧加：

```text
--fpga-kv-gqa-protocol raw-kv-gqa --fpga-kv-gqa-port 50053
```

除 RMSNorm 和 KV/GQA 外，其它算子 wrapper 仍是接入占位，会返回
`FPGA_STATUS_UNSUPPORTED`，直到对应的 Vivado/Vitis driver 被集成进来。
