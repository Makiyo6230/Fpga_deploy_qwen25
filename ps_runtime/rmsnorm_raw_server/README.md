# RMSNorm Raw Server

This directory contains the legacy board-verified AXU9EGB lwIP RMSNorm raw
server. It is kept as a fallback for `--fpga-runtime-protocol raw-rmsnorm`.

Use `echo.c` as the source for the Vitis `lwIP Echo Server` application:

```text
rms_worksapce/rmsnorm_raw_server/src/echo.c
```

The server protocol is the legacy single-op raw RMSNorm frame:

```text
request  = "OFRMSRQ1" + request_id + row_count + hidden_size + eps_bits
           + input_bytes + weight_bytes + flags + input_bf16 + weight_bf16
response = "OFRMSRP1" + request_id + status + output_bytes
           + hw_time_us + total_time_us + output_or_error_payload
```

Current verified limits:

```text
hidden_size = 896
row_count   = 1..36
wire dtype  = BF16 uint16 little-endian
TCP port    = 50052
```

This file is intentionally kept separate from `ps_runtime/qwen_runtime_server/`
so the old raw bring-up path remains reproducible while the default Orin path
uses the generic `OFQWNRQ1` runtime protocol.
