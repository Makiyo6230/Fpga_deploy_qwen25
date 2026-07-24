# rmsnorm_layer0_prefill_legacy

This is the currently verified RMSNorm HLS IP from `D:\FPGA_PRO\RMS\rms0`.

It is not the final generic `qwen25_rmsnorm_bf16` IP. The legacy IP computes a
fixed 36x896 BF16 RMSNorm block and exposes only `eps` as a scalar register.
The Vitis raw server pads requests with fewer than 36 rows and returns only the
active rows to Orin.

Framework mapping:

```text
Orin CLI module: --fpga-modules rmsnorm
Orin backend   : orin_runtime/rmsnorm_backend.py
PS server      : ps_runtime/qwen_runtime_server/echo.c
PS wrapper     : ps_runtime/qwen_runtime_server/op_rmsnorm_legacy.c
PL IP driver   : xrmsnorm_layer0_prefill.*
Protocol       : OFQWNRQ1/OFQWNRP1, opcode=RUN_RMSNORM
```

For prompts longer than 36 tokens, use:

```text
--prefill-chunk-size 36
```

The future replacement is `pl_ips/qwen25_rmsnorm_bf16`, which adds `row_count`
as an HLS register. The Orin-side protocol can stay `OFQWNRQ1`; only the PS
server internals need to move from `xrmsnorm_layer0_prefill` to the generated
`xqwen25_rmsnorm_bf16` driver.
