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
board-resident PL DDR cache, and can optionally emit 14-head repeated K/V debug
data. In the current generic Qwen runtime this is used as a mirror path: Orin
still keeps the local PyTorch KV cache for attention correctness, while the
board path validates Ethernet framing, PS buffer staging, PL DDR addressing and
the GQA repeat datapath.

## Current Address Map

```text
scalar AXI-Lite base  = 0xB0000000
pointer AXI-Lite base = 0xB0010000
PL DDR K cache base   = 0x00000000
PL DDR V cache base   = 0x00C00000
```

The generic PS runtime is split into a TCP server and an IP wrapper:

```text
ps_runtime/qwen_runtime_server/echo.c
ps_runtime/qwen_runtime_server/op_kv_gqa_ddr.c
ps_runtime/qwen_runtime_server/op_kv_gqa_ddr.h
```

The Orin backend is implemented in:

```text
orin_runtime/kv_gqa_backend.py
```
