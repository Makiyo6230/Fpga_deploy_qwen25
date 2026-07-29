# RMSNorm Orin Backend

Runtime backend:

```text
orin_runtime/rmsnorm_backend.py
```

The backend converts `hidden_states` and RMSNorm `weight` to BF16 little-endian
words, packs an `OFQWNRQ1` `RUN_RMSNORM` request, and converts the BF16 response
back to a Torch tensor on the original device.

Shape constraints currently enforced by the board path:

```text
hidden_size = 896
row_count   = 1..36
```
