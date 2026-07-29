# GQA Repeat Tests

Current validation is indirect through the KV/GQA smoke test:

```text
python tools/test_runtime_rms_kv_gqa_chain.py --host <board-ip> --port 50052
```

The expected logical layout is:

```text
input  [1, 2, cache_len, 64]
output [1, 14, cache_len, 64]
```

Each KV head is repeated seven times to fill fourteen query heads.
