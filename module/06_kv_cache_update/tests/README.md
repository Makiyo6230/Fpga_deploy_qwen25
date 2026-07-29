# KV Cache Update Tests

Primary smoke test:

```text
python tools/test_runtime_rms_kv_gqa_chain.py --host <board-ip> --port 50052
```

Full model bring-up enables this path with:

```text
--fpga-modules kv_gqa
```

The Orin backend still owns sequence bookkeeping. The board path appends K/V to
PL DDR cache and can return debug repeated K/V for validation.
