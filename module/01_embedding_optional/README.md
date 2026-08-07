# 01 Token Embedding Optional Module

Token embedding for Qwen2.5-0.5B-Instruct.

The FPGA kernel reads token IDs and the fp16 embedding table from PS DDR and
writes `[token_count, hidden_size]` fp16 hidden states back to PS DDR.

Default production shape:

- `token_count <= 36`
- `hidden_size = 896`
- `vocab_size = 151936`
- `embedding_table` layout: row-major `[vocab_size, hidden_size]`
- output layout: row-major `[token_count, hidden_size]`

Build:

```tcl
vitis_hls -f hls/run_export_ip.tcl
```

Current Vivado integration script:

```tcl
source D:/master/yan/LLM/code/Fpga_deploy_qwen25-github/module/01_embedding_optional/vivado/add_token_embedding_to_current_vivado.tcl
```
