# GQA Repeat Status

Current status:

```text
logical contract documented
standalone IP not integrated
FPGA_IP_GQA_REPEAT available=0
op_gqa_repeat_run returns FPGA_STATUS_UNSUPPORTED
```

Board-verified repeated K/V output exists through:

```text
module/06_kv_cache_update
qwen_kv_gqa_ddr debug repeat mode
```

This distinction is intentional. Do not advertise standalone `gqa_repeat` as an
available PL IP until it has its own AXI-Lite base address and PS register
wrapper.
