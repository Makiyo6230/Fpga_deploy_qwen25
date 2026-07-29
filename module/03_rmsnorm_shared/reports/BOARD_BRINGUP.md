# RMSNorm Board Bring-Up

Verified board log:

```text
[RMSNorm] legacy driver active base=0xA0000000 device=0
[RMSNorm] start rows=36 fixed_rows=36 input=64512 fixed_input=64512 weight=1792 out=64512 eps=0x358637BD
[RMSNorm] addr input=0x00200040 weight=0x04200040 out=0x08200040
[RMSNorm] done ctrl=0x00000004 polls=5489
```

Interpretation:

```text
base=0xA0000000       AXI-Lite control address is mapped
fixed_rows=36         legacy IP still uses fixed prefill shape
eps=0x358637BD        float32 bits for 1e-6
ctrl=0x00000004       ap_done observed through generated driver
```

Known limit:

```text
Requests with row_count > 36 must be chunked on Orin.
```
