# QKV HLS 地址流、AXI 访存与 SCALE-Sim 对比

这个目录只做 Module 04 QKV 的服务器侧实验，不修改现有 HLS/IP。

## 模型

- B0 `B0_current_hls`：对应当前 `qkv_kernel.cpp` 的 `[OUT,H]` 权重布局、`OUT_PAR=4`、32-bit AXI、无 burst。
- B1 `B1_packed_w4`：将权重布局改成 `[OUT/4,H,4]`，每次读取 4 个 BF16，按 64-bit packed load 和 16-beat burst 估算。
- `II=1`：乐观的流水目标。
- `II=4`：对应当前 4 个浮点累加器的递归约束，用来避免只看访存而高估端到端收益。

`hls_trace_adapter.py` 按当前 `linear_layer()` 的循环顺序生成实际 BF16/packed 地址；
`axi_request_model.py` 将地址流转换成 AXI beat、burst、地址跳变和总线周期统计。
这两个模块独立于 SCALE-Sim，避免把不规则 HLS 访存强行映射成规则 GEMM demand matrix。

## 本地运行

```bash
python tools/qkv_scalesim/qkv_benchmark.py \
  --golden-root integration_tests/golden_traces/qwen25_0p5b_instruct_full_generation_trace \
  --out-dir tools/qkv_scalesim/results
```

## 服务器运行

在服务器的 SCALE-Sim 虚拟环境中运行（同时执行独立地址模型和 SCALE-Sim）：

```bash
/home/makiyo/tools/SCALE-Sim/.venv/bin/python \
  tools/qkv_benchmark.py \
  --golden-root golden \
  --out-dir results \
  --run-scalesim \
  --scalesim-python /home/makiyo/tools/SCALE-Sim/.venv/bin/python \
  --scalesim-root /home/makiyo/tools/SCALE-Sim
```

golden trace 中只包含中间输入/输出，没有 Q/K/V 权重文件，因此功能检查使用确定性合成权重；访存规模和 GEMM 维度仍使用真实 Qwen2.5-0.5B 形状。

只运行独立 HLS/AXI 模型时可以省略 `--run-scalesim`。Prefill 的 SCALE-Sim trace 生成较慢，建议先用 `--cases 01_decode_token_01` 验证环境，再运行完整 case。

输出：

- `qkv_benchmark.csv`：B0/B1 的 BF16 逻辑量、AXI beat、burst 和估算周期。
- `qkv_benchmark.json`：完整结果、golden 输入形状、功能检查、HLS 地址流摘要和 SCALE-Sim 执行信息。
- 每个 case/variant 下的 `qkv_topology.csv`、`scalesim.cfg` 和 SCALE-Sim 输出。

本次服务器实测数字与结论见 [`RESULTS.md`](RESULTS.md)。
