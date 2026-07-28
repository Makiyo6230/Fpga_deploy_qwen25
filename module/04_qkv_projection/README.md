
# 04 Q/K/V Projection

BF16-storage, fp32-accumulate Q/K/V projection for Qwen2.5-0.5B.

```text
Top: qkv_proj
Target: xczu9eg-ffvb1156-2-i
IP: user.org:qkv:qkv_proj:3.0
AXI memory dtype: BF16 uint16 little-endian
Compute: fp32 multiply/accumulate, BF16 RNE output
T=36 CSim and small RTL CoSim: bit-exact PASS
```

The formal deploy runtime integration is pending. In particular,
`ps_runtime/op_qkv_projection` must add q/k/v bias buffers or define a PS-side
resident bias policy; the HLS top requires `bq`, `bk` and `bv`. Real-board
validation recorded for v2.0 fp32 does not apply to this v3.0 BF16 IP.
