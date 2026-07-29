# GQA Repeat Orin Backend

There is no standalone GQA repeat backend today. The active path is:

```text
orin_runtime/kv_gqa_backend.py
```

It requests repeated K/V debug output from the combined KV/GQA board IP by using
`KV_GQA_FLAG_DEBUG_REPEAT` in the `RUN_KV_CACHE_UPDATE` request.
