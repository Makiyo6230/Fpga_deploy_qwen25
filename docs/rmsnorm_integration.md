# RMSNorm Integration

The maintained RMSNorm path is the generic framework runtime:

```text
Orin qwen2_generate_fpga.py
  --fpga-modules rmsnorm
        |
        | OFQWNRQ1/OFQWNRP1, opcode=RUN_RMSNORM
        v
ps_runtime/src/fpga_tcp_server.c
        |
        v
ps_runtime/src/fpga_runtime.c
        |
        v
ps_runtime/src/op_rmsnorm.c
        |
        | HAVE_QWEN25_RMSNORM_BF16_DRIVER
        v
qwen25_rmsnorm_bf16
```

Old RMSNorm bring-up paths and raw RMSNorm servers have been removed from the
repository. The main framework should be built only with the generic driver:

```text
XILINX_STANDALONE
HAVE_QWEN25_RMSNORM_BF16_DRIVER
```

Protocol payload:

```text
u32 row_count
u32 hidden_size
u32 eps_bits
u32 input_bytes
u32 weight_bytes
bf16 input[row_count, hidden_size]
bf16 weight[hidden_size]
```

Current fixed shape:

```text
hidden_size = 896
wire dtype = bf16_uint16_le
```

Local smoke test:

```text
python tools/rmsnorm_runtime_smoke_test.py
```
