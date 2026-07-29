# GQA Repeat Vivado Notes

No standalone `gqa_repeat` IP is address-mapped in the current verified Vivado
design.

Current registry expectation:

```text
gqa_repeat base=0x00000000 available=0
```

If a future standalone IP is added, assign it a dedicated 64K AXI-Lite control
window and update:

```text
ps_runtime/include/fpga_platform_config.h
ps_runtime/src/ip_registry.c
ps_runtime/src/op_gqa_repeat.c
orin_runtime/protocol.py
```
