# KV Cache Update Vivado Integration

Required address map:

```text
qwen_kv_gqa_ddr/s_axi_control   = 0xB0000000, Range 64K
qwen_kv_gqa_ddr/s_axi_control_r = 0xB0010000, Range 64K
```

The IP must also have access to the PL DDR cache window used for persistent K/V:

```text
K cache base = 0x00000000
V cache base = 0x00C00000
```

Keep the scalar and pointer AXI-Lite control segments visible to the Zynq PS
runtime.
