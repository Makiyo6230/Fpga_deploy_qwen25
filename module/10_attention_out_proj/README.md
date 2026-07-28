
# 10 Attention Output Projection

BF16-storage, fp32-accumulate attention output projection.

```text
Top: attention_output_projection
Target: xczu9eg-ffvb1156-2-i
IP: user.org:llm:attention_output_projection:3.0
AXI memory dtype: BF16 uint16 little-endian
Compute: fp32 multiply/accumulate, BF16 RNE output
T=36 CSim and small RTL CoSim: bit-exact PASS
```

Formal `OFQWNRQ1` PS dispatch, Orin backend and v3.0 board validation remain
pending.
