# KV Cache Update IP Repository Notes

Current board integration uses the existing `qwen_kv_gqa_ddr` IP from the
Vivado project, with its interface contract mirrored in:

```text
pl_ips/qwen_kv_gqa_ddr.yaml
```

This module directory does not duplicate the generated IP repository. Generated
Vivado/Vitis output should stay outside Git unless a small exported IP handoff
is intentionally curated.
