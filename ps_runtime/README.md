# PS 侧运行时

这是 Qwen2.5 FPGA 部署中运行在 Zynq PS 侧的 runtime 框架。

该层负责：

- TCP 请求解析。
- DDR buffer 分配和 cache 策略。
- HLS IP base address 注册。
- 算子 wrapper 调用。
- 粗粒度模型调度。

当前文件是集成占位。等每个 HLS IP 可用后，需要把对应的 unsupported wrapper 替换为 Vitis HLS 生成 driver 的实际调用。
