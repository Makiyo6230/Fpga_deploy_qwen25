# Qwen Runtime Server

This is the framework-protocol Zynq PS server for the current RMSNorm bring-up.
Use `echo.c` to replace the source file in a Vitis `lwIP Echo Server`
application.

The TCP protocol is the generic runtime protocol:

```text
request  = OFQWNRQ1 + request_id + opcode + flags + payload_bytes + reserved0 + payload
response = OFQWNRP1 + request_id + status + payload_bytes + hw_time_us + total_time_us + payload
```

Current supported opcodes:

```text
PING        = 0
RUN_RMSNORM = 1
```

The RMSNorm implementation still reuses the board-verified legacy HLS IP
`rmsnorm_layer0_prefill`, so the current limit remains:

```text
hidden_size = 896
row_count   = 1..36
wire dtype  = BF16 uint16 little-endian
```

Run Orin with the default generic mode:

```text
python -m orin_runtime.qwen2_generate_fpga \
  --model-path /home/nvidia/models/Qwen2.5-0.5B-Instruct \
  --device cuda:0 \
  --dtype float16 \
  --fpga-host 192.168.1.10 \
  --fpga-port 50052 \
  --fpga-modules rmsnorm \
  --fpga-ping
```

If you boot the older raw RMSNorm server instead, add:

```text
--fpga-runtime-protocol raw-rmsnorm
```
