# PS Runtime

Zynq PS-side runtime for the Qwen2.5 FPGA deployment.

The maintained framework path is:

```text
ps_runtime/src/fpga_tcp_server.c
  -> ps_runtime/src/fpga_runtime.c
  -> ps_runtime/src/op_rmsnorm.c
  -> ps_runtime/src/op_kv_cache.c
  -> ps_runtime/src/op_lm_head.c
  -> ps_runtime/src/op_qkv_projection.c
  -> ps_runtime/src/op_attention_out_proj.c
  -> ps_runtime/src/op_add.c
  -> ps_runtime/src/op_swiglu_mlp.c
```

It uses the generic `OFQWNRQ1/OFQWNRP1` protocol on TCP port `50052`.

Supported opcodes:

```text
PING
RUN_RMSNORM
RUN_KV_CACHE_UPDATE
RUN_LM_HEAD
RUN_QKV_PROJECTION
RUN_ATTENTION_OUT_PROJ
RUN_ADD
RUN_SWIGLU_MLP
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

RUN_QKV_PROJECTION:
  ps_runtime/src/op_qkv_projection.c
  board path = qkv_proj register wrapper
  base = 0xA0030000
  rows <= 36, hidden = 896, bf16 wire

RUN_ATTENTION_OUT_PROJ:
  ps_runtime/src/op_attention_out_proj.c
  board path = attention_output_projection register wrapper
  base = 0xA0010000
  rows <= 36, hidden = 896, bf16 wire

RUN_ADD:
  ps_runtime/src/op_add.c
  board path = attention_residual_add register wrapper
  base = 0xA0020000
  rows <= 36, hidden = 896, bf16 wire

RUN_SWIGLU_MLP:
  ps_runtime/src/op_swiglu_mlp.c
  board path = swiglu_mlp register wrapper
  base = 0xA6000000
  rows <= 36, hidden = 896, intermediate = 4864
  input/weight fp16, output fp32

RUN_LM_HEAD:
  ps_runtime/src/op_lm_head.c
  board path = lm_head_argmax register wrapper
  base = 0xA2000000
  hidden = 896, vocab = 151936, fp16
```

Unavailable `op_*.c/h` files should keep returning `FPGA_STATUS_UNSUPPORTED`
until the corresponding PL IP is integrated and address-mapped.

For a Vitis lwIP app, keep the board-generated `main.c`/platform files and copy
`ps_runtime/include/*.h` plus `ps_runtime/src/*.c` into the app `src/`. The old
bring-up `echo.c` file can remain as an empty placeholder, but it must not define
`start_application()`, `print_app_header()`, or `transfer_data()`.

The current verified Vitis application source is:

```text
D:\FPGA_PRO\llme_workspace\qwen25_hw\src
```

When creating a new Vitis workspace, copy the maintained files from this
repository into the new app `src/`, then rebuild BSP and application. The lwIP
generic PHY fallback is not part of these app sources; reapply the patched
`xemacpsif_physpeed.c` into the generated BSP if the board reports speed `0` or
gets stuck during PHY autonegotiation.
