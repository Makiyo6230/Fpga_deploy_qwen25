# qwen_kv_gqa_ddr

Board-verified KV cache update + GQA repeat IP for Qwen2.5-0.5B.

This adapter was derived from the existing bring-up workspaces without changing
those source projects:

```text
D:\FPGA_PRO\rmsnorm_axu9egkv_gqa
D:\FPGA_PRO\kv_cache_workspace
D:\master\yan\LLM\code\LLM-FPGA\qwen25_0p5b_python_reference
```

## Runtime Role

The IP receives post-RoPE K/V slices shaped `[1, 2, T, 64]`, appends them to
board-resident PL DDR cache, and emits 14-head repeated K/V data for the current
attention step. In the generic Qwen runtime, attention consumes this FPGA
repeated K/V output when `--fpga-modules kv_gqa` is enabled. Orin still keeps a
local KV cache for length management and debug comparison.

Current runtime limit: the repeated-output path is bounded by the IP debug
buffer and supports `cache_len <= 64`.

## Current Address Map

```text
scalar AXI-Lite base  = 0xB0000000
pointer AXI-Lite base = 0xB0010000
PL DDR K cache base   = 0x00000000
PL DDR V cache base   = 0x00C00000
```

The generic PS runtime is split into a TCP server and an IP wrapper:

```text
ps_runtime/src/fpga_tcp_server.c
ps_runtime/src/fpga_runtime.c
ps_runtime/src/op_kv_cache.c
```

The Orin backend is implemented in:

```text
orin_runtime/kv_gqa_backend.py
```
