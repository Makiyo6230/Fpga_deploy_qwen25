# Qwen Runtime Server

This is the framework-protocol Zynq PS server for the current RMSNorm + KV/GQA
bring-up. Build it in a Vitis `lwIP Echo Server` application generated from the
XSA that contains both HLS IP blocks.

Copy these files into the app `src/` directory:

```text
echo.c
op_rmsnorm_legacy.c
op_rmsnorm_legacy.h
op_kv_gqa_ddr.c
op_kv_gqa_ddr.h
```

Remove or exclude older raw server files from the build, especially:

```text
lwip_rmsnorm_raw_server.c
lwip_kv_gqa_raw_server.c
```

The TCP protocol is the generic runtime protocol:

```text
request  = OFQWNRQ1 + request_id + opcode + flags + payload_bytes + reserved0 + payload
response = OFQWNRP1 + request_id + status + payload_bytes + hw_time_us + total_time_us + payload
```

Current supported opcodes:

```text
PING                = 0
RUN_RMSNORM         = 1
RUN_KV_CACHE_UPDATE = 13
```

The RMSNorm implementation still reuses the board-verified legacy HLS IP
`rmsnorm_layer0_prefill`, so the current limit remains:

```text
hidden_size = 896
row_count   = 1..36
wire dtype  = BF16 uint16 little-endian
```

The KV/GQA implementation mirrors the board-verified `qwen_kv_gqa_ddr` IP from:

```text
D:\FPGA_PRO\rmsnorm_axu9egkv_gqa
D:\FPGA_PRO\kv_cache_workspace
```

The generic server keeps RMSNorm and KV/GQA on one TCP endpoint, so the Orin
side can run both modules with the same `--fpga-host` and `--fpga-port`.

KV/GQA constraints:

```text
layers       = 24
kv_heads     = 2
q_heads      = 14
head_dim     = 64
token_count  = 1..64 per request
max_seq      = 2048
wire dtype   = BF16 uint16 little-endian
control      = 0xB0000000 / 0xB0010000
PL DDR K/V   = 0x00000000 / 0x00C00000
```

Run Orin with the default generic mode:

```text
python -m orin_runtime.qwen2_generate_fpga \
  --model-path /home/nvidia/models/Qwen2.5-0.5B-Instruct \
  --device cuda:0 \
  --dtype float16 \
  --fpga-host 192.168.1.10 \
  --fpga-port 50052 \
  --fpga-modules rmsnorm,kv_gqa \
  --prefill-chunk-size 36 \
  --fpga-ping
```

If you boot the older raw RMSNorm server instead, add:

```text
--fpga-runtime-protocol raw-rmsnorm
```

If you boot the older raw KV/GQA server from the reference workspace instead of
this generic server, use `--fpga-kv-gqa-protocol raw-kv-gqa`; by default that
talks to TCP port `50053`.
