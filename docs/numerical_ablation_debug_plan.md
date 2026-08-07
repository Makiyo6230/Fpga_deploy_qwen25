# 多模块数值消融排查计划

当 Orin 端全模块命令能跑完，但生成 token/response 明显不对时，按本文顺序定位。

示例异常：

```text
generated_ids = [11]
generated_tokens = [","]
response = ","
```

这说明 TCP/PS/PL 调用链路能跑通，但至少一个 FPGA 模块输出数值、layout、weight
缓存或 dtype 转换与 PyTorch reference 不一致。

## 1. 先跑 CPU baseline

```bash

source /home/nvidia/venvs/qwen25/bin/activate

python -m orin_runtime.qwen2_generate_fpga \
  --model-path /home/nvidia/models/Qwen2.5-0.5B-Instruct \
  --device cuda:0 \
  --dtype float16 \
  --fpga-modules none \
  --max-new-tokens 1 \
  --debug-logits-topk 10 \
  --output-json debug_cpu.json
```

记录：

```text
generated_ids
response
```

后续每个 FPGA 单模块结果都和这个 baseline 对比。

## 2. 单模块消融

通用参数：

```bash
BASE_ARGS="--model-path /home/nvidia/models/Qwen2.5-0.5B-Instruct --device cuda:0 --dtype float16 --fpga-host 192.168.8.190 --fpga-port 50052 --fpga-ping --fpga-timeout 600 --max-new-tokens 1"
```

### LM Head Only

```bash
python -m orin_runtime.qwen2_generate_fpga $BASE_ARGS \
  --fpga-modules lm_head \
  --debug-logits-topk 10 \
  --output-json debug_lm_head.json
```

如果这里已经变成 `","`，优先检查 LM head weight layout、weight cache、argmax/logits
返回和 `model.embed_tokens.weight` 是否一致。

### RMSNorm Only

```bash
python -m orin_runtime.qwen2_generate_fpga $BASE_ARGS \
  --fpga-modules rmsnorm \
  --debug-logits-topk 10 \
  --output-json debug_rmsnorm.json
```

RMSNorm 当前使用 legacy 36-row IP。若单模块错误，检查 padding、BF16 round、eps 和
`row_count<=36` 分块。

### KV/GQA Only

```bash
python -m orin_runtime.qwen2_generate_fpga $BASE_ARGS \
  --fpga-modules kv_gqa \
  --debug-logits-topk 10 \
  --output-json debug_kv_gqa.json
```

当前 attention 会使用 FPGA 返回的 repeated K/V，因此如果这里出错，重点检查
`[1,2,T,64] -> [1,14,T,64]` repeat layout、cache_len 和 start_pos。

### QKV Projection Only

```bash
python -m orin_runtime.qwen2_generate_fpga $BASE_ARGS \
  --fpga-modules qkv_projection \
  --debug-logits-topk 10 \
  --output-json debug_qkv_projection.json
```

若错误，重点检查 Q/W/B payload 顺序、weight layout、Q/K/V reshape：

```text
q: [1,T,896] -> [1,14,T,64]
k/v: [1,T,128] -> [1,2,T,64]
```

### Attention Output Projection Only

```bash
python -m orin_runtime.qwen2_generate_fpga $BASE_ARGS \
  --fpga-modules attention_out_proj \
  --debug-logits-topk 10 \
  --output-json debug_attention_out_proj.json
```

若错误，重点检查 context flatten 顺序：

```text
[1,14,T,64] -> [1,T,896]
```

### Residual Add Only

```bash
python -m orin_runtime.qwen2_generate_fpga $BASE_ARGS \
  --fpga-modules residual_add \
  --debug-logits-topk 10 \
  --output-json debug_residual_add.json
```

Residual add 应最容易对齐。若它单独出错，优先检查 BF16 输入/输出转换和 response
payload 长度。

### SwiGLU MLP Layer 0 Only

```bash
python -m orin_runtime.qwen2_generate_fpga $BASE_ARGS \
  --fpga-modules swiglu_mlp \
  --fpga-swiglu-mlp-layers 0 \
  --fpga-swiglu-mlp-max-rows 36 \
  --debug-logits-topk 10 \
  --output-json debug_swiglu_layer0.json
```

当前默认只 offload layer 0。若想测试全部 MLP 层，显式使用：

```bash
python -m orin_runtime.qwen2_generate_fpga $BASE_ARGS \
  --fpga-modules swiglu_mlp \
  --fpga-swiglu-mlp-layers all \
  --fpga-swiglu-mlp-max-rows 36 \
  --debug-logits-topk 10 \
  --output-json debug_swiglu_all.json
```

## 3. 二分组合

如果所有单模块都正确，再按组合排查：

```bash
--fpga-modules qkv_projection,kv_gqa
--fpga-modules qkv_projection,attention_out_proj,residual_add
--fpga-modules rmsnorm,qkv_projection,kv_gqa,attention_out_proj,residual_add
--fpga-modules rmsnorm,qkv_projection,kv_gqa,attention_out_proj,residual_add,lm_head
--fpga-modules rmsnorm,kv_gqa,lm_head,qkv_projection,attention_out_proj,residual_add,swiglu_mlp
```

组合错误但单模块正确时，通常是中间 tensor dtype/layout 累积误差、cache 状态、weight
cache 或某个模块对输入精度的假设不一致。

每个组合命令都建议加：

```bash
--debug-logits-topk 10
```

然后比较 `debug_final_logits_topk`。如果正确 token `104198` 仍在 top-3 附近，通常是
精度/舍入累积导致 top1 翻转；如果 `104198` 完全掉出 top-10，优先怀疑 layout、weight
顺序、cache 或地址复用问题。

## 4. 当前异常的优先怀疑顺序

对 `generated_ids=[11]` 的全模块结果，建议优先查：

```text
1. lm_head only
2. qkv_projection only
3. kv_gqa only
4. attention_out_proj only
5. residual_add only
6. rmsnorm only
7. swiglu_mlp layer0 only
```

原因是最终 token 由 LM head logits 决定；如果 LM head only 正确，再往前查最影响
attention hidden state 的 QKV/KV/GQA/attention output path。
