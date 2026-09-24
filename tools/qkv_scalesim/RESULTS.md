# QKV B0/B1 服务器对比结果

## 测试范围

- 模块：`module/04_qkv_projection`。
- 真实输入：`qwen25_0p5b_instruct_full_generation_trace` 的 layer 00 中间数据。
- Prefill：`T=36`；Decode：`T=1`。
- 形状：`H=896`，`Q/K/V=(896,128,128)`，`OUT_PAR=4`，存储类型 BF16。
- golden trace 没有 Q/K/V 权重文件，因此功能检查使用确定性合成权重；访存数量和 GEMM 维度使用真实工程形状。

## 两个版本

| 版本 | 权重布局/读取 | 用途 |
|---|---|---|
| B0 `B0_current_hls` | `[OUT,H]`，每个 BF16 通过 32-bit AXI 标量读取，无 burst | 当前 HLS 访存行为模型 |
| B1 `B1_packed_w4` | `[OUT/4,H,4]`，一次读取 4 个 BF16，64-bit packed load，16-beat burst | 连续权重访问优化模型 |

## 独立 HLS 地址流 + AXI 模型结果

`II=1` 用于观察访存改善的上限；`II=4` 用于模拟当前 4 路浮点累加器的递归约束。

本版本不是只按元素数量计算：`hls_trace_adapter.py` 实际按
`t → output tile → h → lane` 生成地址，`axi_request_model.py` 再按总线宽度和 burst 长度统计请求。
为避免生成几十 GB 的 CSV，地址流采用迭代器在线消费，只保留摘要和地址样例。

| Case | II | B0 估算 cycles | B1 估算 cycles | 周期 speedup | B0 权重 beats | B1 权重 beats | burst 减少 |
|---|---:|---:|---:|---:|---:|---:|---:|
| Prefill `T=36` | 1 | 37,158,912 | 9,289,728 | 4.00× | 37,158,912 | 9,289,728 | 64× |
| Prefill `T=36` | 4 | 37,158,912 | 37,158,912 | 1.00× | 37,158,912 | 9,289,728 | 64× |
| Decode `T=1` | 1 | 1,032,192 | 258,048 | 4.00× | 1,032,192 | 258,048 | 64× |
| Decode `T=1` | 4 | 1,032,192 | 1,032,192 | 1.00× | 1,032,192 | 258,048 | 64× |

两种版本的权重有效数据量相同；B0 权重总线传输约为 B1 的 2×（32-bit 对 64-bit），B1 的主要收益是减少非连续标量事务、提高 burst 连续性。

Prefill Q 投影的前 8 个物理 AXI 地址样例为：B0 `0,1792,3584,5376,0,1792,3584,5376`，B1 `0,8,16,24,32,40,48,56`。Prefill 全部 Q/K/V 权重请求中，B0 有 37,148,544 次地址跳变且没有连续 beat；B1 没有地址跳变，连续 beat 为 9,279,360。

功能检查中 B0/B1 的 packed 计算结果全部 `allclose=True`，golden 输入/输出形状检查也通过。

本次新版服务器重测目录为 `server_results_v3_address`，其 CSV 与本地全量运行结果逐行一致。服务器执行使用的是实际地址迭代器，不是只按公式生成的摘要。

## 服务器 SCALE-Sim 结果

服务器：`HomeUbuntuFRP`；Python：`/home/makiyo/tools/SCALE-Sim/.venv/bin/python`。

| Case | B0 SCALE-Sim cycles | B1 SCALE-Sim cycles | 表面 speedup |
|---|---:|---:|---:|
| Prefill `T=36`（含 prefetch） | 9,377,608 | 9,367,240 | 1.0011× |
| Decode `T=1`（含 prefetch） | 295,528 | 295,240 | 1.0010× |

修改后的程序又在服务器完成了 Decode + SCALE-Sim 交叉测试，四个子任务均返回 `rc=0`；其 SCALE-Sim 计算路径、拓扑和配置没有改变，因此数值仍与上表一致。新版独立地址模型的结果保存在 `server_results_v3_address`，交叉测试结果保存在 `server_results_v3_decode_scalesim`。

这个结果不是 B1 优化只有 0.1%，而是 SCALE-Sim 的 GEMM 模型没有接收 HLS 中的任意指针地址序列。它看到的是相同的 `M×N×K` 矩阵乘法和阵列宽度，不能表达 B0 的：

```cpp
W[(o + 0) * H + h]
W[(o + 1) * H + h]
W[(o + 2) * H + h]
W[(o + 3) * H + h]
```

因此本次结论应分开看：

1. SCALE-Sim 可用于确认 GEMM 阵列维度、计算利用率和基础周期量，但不能单独评估本问题的非连续 DDR/AXI 访问。
2. 地址/总线模型给出了本次布局优化的直接收益：`II=1` 下约 4× 周期上限、64× burst 数减少、总线字节约减半。
3. 如果 HLS 实际仍受 4 路浮点累加器依赖限制（近似 `II=4`），端到端周期不会自动变成 4×；访存优化的价值是降低 DDR 压力，并为后续提高 II、增加并行度创造条件。

下一步应在 Vitis HLS 中实现 B1 的实际 packed 权重类型和 burst 接口，再用 csynth/cosim 的 latency、M_AXI 事务或板上计时验证模型结果。
