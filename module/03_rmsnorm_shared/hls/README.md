# RMSNorm HLS Notes

The board-verified path currently uses the legacy exported HLS IP:

```text
rmsnorm_layer0_prefill
```

It accepts a fixed 36-row activation buffer and is controlled by the generated
legacy Vitis driver in the verified Vitis workspace.

The generic source template for future replacement is maintained here:

```text
pl_ips/qwen25_rmsnorm_bf16/qwen25_rmsnorm_bf16.cpp
```

Do not duplicate HLS source here unless the generic RMSNorm IP is actively being
re-exported. This module directory records the contract; `pl_ips/` remains the
single source for the generic template.
