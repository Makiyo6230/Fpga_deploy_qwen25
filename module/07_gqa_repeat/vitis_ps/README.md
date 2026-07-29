# GQA Repeat PS Runtime Integration

Standalone wrapper files:

```text
ps_runtime/src/op_gqa_repeat.c
ps_runtime/include/op_gqa_repeat.h
```

Current behavior:

```text
returns FPGA_STATUS_UNSUPPORTED when called directly
```

This is correct for the current board image because repeated K/V output is
produced by the combined `qwen_kv_gqa_ddr` path in `op_kv_cache.c`.
