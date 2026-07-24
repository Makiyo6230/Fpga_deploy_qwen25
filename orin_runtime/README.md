# Orin Runtime

Orin-side Qwen2.5 inference entrypoint with optional FPGA module backends.

Main entrypoint:

```text
orin_runtime/qwen2_generate_fpga.py
```

Supported FPGA modules:

```text
rmsnorm
kv_gqa
```

Both modules use the generic PS runtime protocol:

```text
OFQWNRQ1/OFQWNRP1
TCP port 50052
RUN_RMSNORM
RUN_KV_CACHE_UPDATE
```

Example:

```text
python -m orin_runtime.qwen2_generate_fpga \
  --model-path /home/nvidia/models/Qwen2.5-0.5B-Instruct \
  --device cuda:0 \
  --dtype float16 \
  --fpga-host 192.168.1.10 \
  --fpga-port 50052 \
  --fpga-modules rmsnorm,kv_gqa \
  --fpga-ping
```

The old RMSNorm raw protocol is removed. Use the generic runtime server in
`ps_runtime/src` for board deployment.
