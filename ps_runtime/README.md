# PS 侧运行时

这是 Qwen2.5 FPGA 部署中运行在 Zynq PS 侧的 runtime 框架。

该层负责：

- TCP 请求解析。
- DDR buffer 分配和 cache 策略。
- HLS IP base address 注册。
- 算子 wrapper 调用。
- 粗粒度模型调度。

当前可上板的通用 runtime server 放在：

```text
ps_runtime/qwen_runtime_server/echo.c
```

它使用 `OFQWNRQ1/OFQWNRP1` 协议，支持 `PING` 和 `RUN_RMSNORM`，内部复用当前已验证的 `rmsnorm_layer0_prefill` HLS IP。

旧 raw RMSNorm server 仍保留在：

```text
ps_runtime/rmsnorm_raw_server/echo.c
```

只有当 Orin 加 `--fpga-runtime-protocol raw-rmsnorm` 时才使用旧 raw server。后续接更多算子时，再把通用 server 迁移到 `ps_runtime/src/fpga_tcp_server.c` + `fpga_runtime_dispatch()`。
