# RMSNorm Tests

Current board-level validation is covered by the full runtime command in:

```text
docs/current_stage_summary_20260728.md
```

For isolated host-side protocol testing, use:

```text
tools/rmsnorm_runtime_smoke_test.py
```

The current board path validates functional continuation of Qwen2.5 inference
rather than bit-for-bit equality against a saved trace.
