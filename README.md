# Fpga_deploy_qwen25

Framework for deploying selected Qwen2.5 modules from Orin to a Zynq
UltraScale+ MPSoC FPGA runtime.

Maintained runtime path:

```text
Orin Python
  -> OFQWNRQ1/OFQWNRP1 TCP protocol
  -> ps_runtime/src/fpga_tcp_server.c
  -> ps_runtime/src/fpga_runtime.c
  -> ps_runtime/src/op_rmsnorm.c
  -> ps_runtime/src/op_kv_cache.c
  -> PL IP
```

Supported FPGA modules:

```text
rmsnorm
kv_gqa
```

Supported opcodes:

```text
PING
RUN_RMSNORM
RUN_KV_CACHE_UPDATE
```

Example Orin command:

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

Board smoke test:

```text
python tools/test_runtime_rms_kv_gqa_chain.py --host 192.168.1.10 --port 50052
```

Legacy bring-up and raw RMSNorm server paths have been removed. New modules
should integrate through `ps_runtime/src/fpga_runtime.c` and focused operator
wrappers under `ps_runtime/src/`.
