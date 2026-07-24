# PS Runtime

Zynq PS-side runtime for the Qwen2.5 FPGA deployment.

The maintained framework path is:

```text
ps_runtime/src/fpga_tcp_server.c
  -> ps_runtime/src/fpga_runtime.c
  -> ps_runtime/src/op_rmsnorm.c
  -> ps_runtime/src/op_kv_cache.c
```

It uses the generic `OFQWNRQ1/OFQWNRP1` protocol on TCP port `50052`.

Supported opcodes:

```text
PING
RUN_RMSNORM
RUN_KV_CACHE_UPDATE
```

RMSNorm requires the generic Vitis driver:

```text
XILINX_STANDALONE
HAVE_QWEN25_RMSNORM_BF16_DRIVER
```

Do not use legacy RMSNorm IPs or raw single-op servers in the main framework.
Those bring-up paths have been removed from the repository.
