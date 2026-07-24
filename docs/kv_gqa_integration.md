# KV/GQA Integration

The maintained KV cache update + GQA repeat path is the generic framework
runtime:

```text
Orin qwen2_generate_fpga.py
  --fpga-modules kv_gqa
        |
        | OFQWNRQ1/OFQWNRP1, opcode=RUN_KV_CACHE_UPDATE
        v
ps_runtime/src/fpga_tcp_server.c
        |
        v
ps_runtime/src/fpga_runtime.c
        |
        v
ps_runtime/src/op_kv_cache.c
        |
        v
qwen_kv_gqa_ddr
```

Request payload:

```text
u32 layer_id
u32 start_pos
u32 token_count
u32 k_bytes
u32 v_bytes
u32 flags
bf16 K[2, token_count, 64]
bf16 V[2, token_count, 64]
```

Response payload:

```text
u32 cache_len
u32 debug_bytes
optional bf16 K_repeat[14, cache_len, 64]
optional bf16 V_repeat[14, cache_len, 64]
```

Current runtime limit:

```text
token_count <= 64
debug repeat cache_len <= 64
max_seq <= 2048
```

Smoke test against the board:

```text
python tools/test_runtime_rms_kv_gqa_chain.py --host 192.168.1.10 --port 50052
```
