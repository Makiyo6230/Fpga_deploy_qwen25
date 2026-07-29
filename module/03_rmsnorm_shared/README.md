# 03 RMSNorm Shared

Framework entry:

```text
OFQWNRQ1 opcode RUN_RMSNORM
orin_runtime/rmsnorm_backend.py
ps_runtime/src/op_rmsnorm.c
ps_runtime/include/op_rmsnorm.h
```

Current board status:

```text
board-verified through legacy rmsnorm_layer0_prefill driver
base address = 0xA0000000
rows         = 1..36
hidden       = 896
wire dtype   = BF16 uint16 little-endian
```

Typical board log:

```text
[RMSNorm] legacy driver active base=0xA0000000 device=0
[RMSNorm] start rows=36 fixed_rows=36 input=64512 fixed_input=64512 weight=1792 out=64512 eps=0x358637BD
[RMSNorm] done ctrl=0x00000004 polls=5489
```

The long-term module target is a generic `qwen25_rmsnorm_bf16` IP that is not
bound to layer0/prefill. The generic HLS template is kept under:

```text
pl_ips/qwen25_rmsnorm_bf16/
```

Until that generic IP is exported and board-validated, the PS runtime keeps the
legacy driver fallback and pads requests to the fixed 36-row legacy HLS shape.

## Directory Map

```text
manifest.yaml        module contract
hls/                 HLS source pointer and template notes
ip_repo/             exported IP repository notes
orin_backend/        Orin runtime hook notes
reports/             board bring-up evidence and known limits
tests/               smoke/golden test notes
vitis_ps/            PS runtime integration notes
vivado/              BD/address-map notes
```
