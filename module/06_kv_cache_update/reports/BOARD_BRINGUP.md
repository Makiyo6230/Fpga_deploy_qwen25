# KV Cache Update Board Bring-Up

Verified runtime registry:

```text
kv_cache base=0xB0000000 available=1
```

Current address map:

```text
scalar AXI-Lite base  = 0xB0000000
pointer AXI-Lite base = 0xB0010000
PL DDR K cache base   = 0x00000000
PL DDR V cache base   = 0x00C00000
```

The standalone `gqa_repeat` registry entry remains unavailable because repeated
output is currently emitted by this combined KV/GQA IP, not by a separate IP.
