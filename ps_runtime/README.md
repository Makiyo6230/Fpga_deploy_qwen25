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

Current board-verified implementations:

```text
RUN_RMSNORM:
  ps_runtime/src/op_rmsnorm.c
  default board path = xrmsnorm_layer0_prefill legacy IP
  hidden_size = 896
  row_count <= 36

RUN_KV_CACHE_UPDATE:
  ps_runtime/src/op_kv_cache.c
  board path = qwen_kv_gqa_ddr register-level adapter
  layers = 24, kv_heads = 2, q_heads = 14, head_dim = 64
  token_count <= 64, max_seq = 2048
```

Other `op_*.c/h` files are kept as placeholders and should return
`FPGA_STATUS_UNSUPPORTED` until the corresponding PL IP is integrated.

For a Vitis lwIP app, keep the board-generated `main.c`/platform files and copy
`ps_runtime/include/*.h` plus `ps_runtime/src/*.c` into the app `src/`. The old
bring-up `echo.c` file can remain as an empty placeholder, but it must not define
`start_application()`, `print_app_header()`, or `transfer_data()`.
