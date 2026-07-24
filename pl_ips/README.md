# PL IP 库

这里存放 HLS IP 的交付说明和导出 IP repository 路径。

每个算子都应该按照 `ip_manifest.example.yaml` 的格式添加一个 manifest。

PS runtime 不应该依赖没有文档化的寄存器偏移。优先使用 Vitis HLS 生成的 driver；如果必须直接写寄存器，需要明确记录每个 offset。

当前已登记的实测/适配 IP：

```text
qwen25_rmsnorm_bf16.yaml          通用 RMSNorm 接口定义。
rmsnorm_layer0_prefill_legacy.yaml 已跑通 RMSNorm legacy IP 适配。
qwen_kv_gqa_ddr.yaml              已跑通 KV cache update + GQA repeat IP 适配。
```
