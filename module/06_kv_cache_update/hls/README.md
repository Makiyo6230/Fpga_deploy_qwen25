# KV Cache Update HLS Notes

Current board IP:

```text
qwen_kv_gqa_ddr
```

Reference manifest:

```text
pl_ips/qwen_kv_gqa_ddr.yaml
pl_ips/qwen_kv_gqa_ddr/
```

This IP combines KV cache update and optional GQA repeated debug output. Keep the
combined behavior documented here until the cache update and repeat stages are
split into independent PL IPs.
