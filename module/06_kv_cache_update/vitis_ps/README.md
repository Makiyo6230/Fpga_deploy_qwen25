# KV Cache Update PS Runtime Integration

Maintained files:

```text
ps_runtime/src/op_kv_cache.c
ps_runtime/include/op_kv_cache.h
```

The wrapper stages compact K/V input into fixed 64-token buffers, writes scalar
and pointer AXI-Lite registers, starts `qwen_kv_gqa_ddr`, checks `cache_len`, and
optionally copies repeated debug output into the TCP response.

New Vitis projects must keep these base addresses aligned with the Vivado
Address Editor:

```text
FPGA_KV_CACHE_BASEADDR           = 0xB0000000
FPGA_KV_CACHE_CONTROL_R_BASEADDR = 0xB0010000
```
