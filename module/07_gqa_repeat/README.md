# 07 GQA Repeat

Framework status:

```text
standalone op_gqa_repeat.c currently returns FPGA_STATUS_UNSUPPORTED
board runtime uses the combined qwen_kv_gqa_ddr path through RUN_KV_CACHE_UPDATE
```

Qwen2.5-0.5B GQA parameters:

```text
q_heads    = 14
kv_heads   = 2
group_size = 7
head_dim   = 64
```

The logical repeat is:

```text
input : K/V [1, 2, cache_len, 64]
output: K/V [1, 14, cache_len, 64]
repeat factor: 14 / 2 = 7
```

Current board-verified implementation is not a separate `gqa_repeat` IP. It is
the debug/repeated-output mode inside:

```text
module/06_kv_cache_update
pl_ips/qwen_kv_gqa_ddr
ps_runtime/src/op_kv_cache.c
orin_runtime/kv_gqa_backend.py
```

Therefore this module is maintained as a logical contract and future split-IP
placeholder. Do not mark `FPGA_IP_GQA_REPEAT` available until a standalone
register wrapper is integrated and address-mapped.

## Directory Map

```text
manifest.yaml        logical module contract
orin_backend/        current combined-backend notes
reports/             status and bring-up evidence
tests/               repeat-layout reference notes
vitis_ps/            current unsupported wrapper notes
vivado/              future standalone BD notes
```
