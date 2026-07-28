# 验证结果

## 1. PS–PL standalone

```text
Accelerator completed in 187 ms
Comparing 32256 output values...
Max absolute difference: 977 x 1e-6
[PASS] SwiGLU MLP output matches golden data
```

## 2. Orin 固定测试包

Orin 上传：

```text
x.bin
w_gate.bin
w_up.bin
w_down.bin
gold_out.bin
```

总计：

```text
26,342,400 bytes
```

板端结果：

```text
[PASS] Orin-PS-PL validation, 187 ms, max diff=978 x 1e-6
```

Orin 响应：

```text
PASS elapsed_ms=187 mismatches=0 max_abs_diff_x1e6=978
```

## 3. Qwen runtime：1 token

```text
[MLP FPGA] layer=0 tokens=36 tiles=1
hw_ms=187.206 weights=uploaded
```

关键 JSON：

```json
{
  "input_token_count": 36,
  "generated_token_count": 1,
  "response": "我是",
  "generate_seconds": 1.472,
  "mlp_backend": "raw-ethernet",
  "mlp_fpga_calls": 1,
  "mlp_fallback_calls": 23,
  "mlp_weight_uploads": 1,
  "mlp_accumulated_hw_time_ms": 187.206
}
```

## 4. Qwen runtime：8 tokens

调用序列：

```text
prefill: layer=0 tokens=36 weights=uploaded
decode : layer=0 tokens=1  weights=cached（7次）
```

关键 JSON：

```json
{
  "generated_token_count": 8,
  "response": "我是Qwen，由阿里云开发",
  "generate_seconds": 3.345,
  "tokens_per_second": 2.3917,
  "mlp_backend": "raw-ethernet",
  "mlp_fpga_calls": 8,
  "mlp_fallback_calls": 184,
  "mlp_weight_uploads": 1,
  "mlp_accumulated_hw_time_ms": 1497.663
}
```

## 结论

已经验证：

```text
Orin真实模型张量
→ TCP/IP
→ Zynq PS DDR
→ AXI HP
→ SwiGLU MLP HLS IP
→ PS输出回传
→ Orin继续Qwen推理并生成token
```
