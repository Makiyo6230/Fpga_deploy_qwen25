# KV/GQA Orin Backend

Runtime backend:

```text
orin_runtime/kv_gqa_backend.py
```

The backend sends compact K/V slices shaped `[1, 2, T, 64]` to the board via
`RUN_KV_CACHE_UPDATE`. When debug repeat is requested, it receives repeated
K/V tensors shaped `[1, 14, cache_len, 64]`.

Current generic TCP port:

```text
50052
```
