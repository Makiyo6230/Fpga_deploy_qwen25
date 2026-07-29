# 06 KV Cache Update

Framework entry:

```text
OFQWNRQ1 opcode RUN_KV_CACHE_UPDATE
orin_runtime/kv_gqa_backend.py
ps_runtime/src/op_kv_cache.c
ps_runtime/include/op_kv_cache.h
```

Current board status:

```text
board-verified through qwen_kv_gqa_ddr
scalar control base  = 0xB0000000
pointer control base = 0xB0010000
K cache PL DDR base  = 0x00000000
V cache PL DDR base  = 0x00C00000
```

The current IP combines two logical jobs:

```text
1. append compact K/V slices into PL DDR cache
2. optionally emit 14-head repeated K/V debug output for GQA
```

This module documents the cache-update side. The GQA repeat contract is
cross-referenced in `module/07_gqa_repeat`.

## Runtime Shape

```text
layers            = 24
q_heads           = 14
kv_heads          = 2
group_size        = 7
head_dim          = 64
max_seq           = 2048
max_update_tokens = 64
wire dtype        = BF16 uint16 little-endian
```

## Directory Map

```text
manifest.yaml        module contract
hls/                 source/reference notes for qwen_kv_gqa_ddr
ip_repo/             exported IP repository notes
orin_backend/        Orin runtime hook notes
reports/             board bring-up evidence and known limits
tests/               smoke/golden test notes
vitis_ps/            PS runtime integration notes
vivado/              BD/address-map notes
```
