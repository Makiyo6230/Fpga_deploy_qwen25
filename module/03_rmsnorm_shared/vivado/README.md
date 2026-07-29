# RMSNorm Vivado Integration

Current board address:

```text
rmsnorm_layer0_prefill/s_axi_control = 0xA0000000, Range 64K
```

The IP data masters must reach the same DDR/HP path used by the PS runtime
activation buffers.

If switching to the generic `qwen25_rmsnorm_bf16` IP, keep the PS runtime
contract stable:

```text
RUN_RMSNORM payload -> input pointer, weight pointer, output pointer, row_count, eps_bits
```
