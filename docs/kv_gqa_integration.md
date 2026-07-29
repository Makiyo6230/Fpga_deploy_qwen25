# KV/GQA Integration

本页记录已验证 KV cache update + GQA repeat 模块如何接入通用工程。

## 来源

参考实现只读，不在本次适配中修改：

```text
D:\master\yan\LLM\code\LLM-FPGA\qwen25_0p5b_python_reference
D:\FPGA_PRO\rmsnorm_axu9egkv_gqa
D:\FPGA_PRO\kv_cache_workspace
```

历史参考源文件：

```text
qwen25_0p5b_python_reference\kv_gqa_fpga_backend.py
qwen25_0p5b_python_reference\test_kv_gqa_tcp.py
kv_cache_workspace\kvcache_app\src\lwip_kv_gqa_raw_server.c
rmsnorm_axu9egkv_gqa\system_wrapper_wrapper.xsa
```

当前 Git 仓库维护路径：

```text
orin_runtime/kv_gqa_backend.py
ps_runtime/src/fpga_tcp_server.c
ps_runtime/src/fpga_runtime.c
ps_runtime/src/op_kv_cache.c
ps_runtime/include/op_kv_cache.h
module/06_kv_cache_update/
module/07_gqa_repeat/
pl_ips/qwen_kv_gqa_ddr.yaml
```

## 通用 runtime 接口

Orin 默认使用通用协议：

```text
request  = OFQWNRQ1 + request_id + opcode + flags + payload_bytes + reserved0 + payload
response = OFQWNRP1 + request_id + status + payload_bytes + hw_time_us + total_time_us + payload
opcode   = RUN_KV_CACHE_UPDATE = 13
```

KV/GQA request payload:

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

KV/GQA response payload:

```text
u32 cache_len
u32 debug_bytes
optional bf16 K_repeat[14, cache_len, 64]
optional bf16 V_repeat[14, cache_len, 64]
```

Flags:

```text
1 = RESET_SESSION
2 = DEBUG_REPEAT
```

## 形状和地址

```text
layers       = 24
kv_heads     = 2
q_heads      = 14
head_dim     = 64
chunk tokens = 1..64
max_seq      = 2048
wire dtype   = bf16_uint16_le
```

Vivado Address Editor / HLS register values used by the current bring-up:

```text
control scalar base = 0xB0000000
control pointer base = 0xB0010000
PL DDR K cache base = 0x00000000
PL DDR V cache base = 0x00C00000
```

## Orin 串联运行

先做轻量级同端口 smoke test：

```text
python tools/test_runtime_rms_kv_gqa_chain.py \
  --host 192.168.1.10 \
  --port 50052
```

在 Orin 上进入工程根目录，只上传/使用 `orin_runtime` 也可以，但联跑时建议保留
`tools` 便于本地 mock 验证。

```text
python -m orin_runtime.qwen2_generate_fpga \
  --model-path /home/nvidia/models/Qwen2.5-0.5B-Instruct \
  --device cuda:0 \
  --dtype float16 \
  --fpga-host 192.168.1.10 \
  --fpga-port 50052 \
  --fpga-modules rmsnorm,kv_gqa \
  --prefill-chunk-size 36 \
  --fpga-ping
```

`--prefill-chunk-size 36` 是为了匹配当前 RMSNorm legacy IP 的 `row_count <= 36`。
KV/GQA 自身会按 `--fpga-kv-gqa-max-update-tokens 64` 再切块。

## 板端

用包含 `rmsnorm_layer0_prefill` 和 `qwen_kv_gqa_ddr` 的 XSA 创建 Vitis lwIP app，
将当前仓库中受维护的 runtime 文件复制到 app 的 `src/`：

```text
ps_runtime/src/*.c
ps_runtime/include/*.h
```

旧 raw server 文件需要删除或从 build 中 exclude：

```text
lwip_rmsnorm_raw_server.c
lwip_kv_gqa_raw_server.c
```

启动后应看到：

```text
Supported opcodes: PING, RUN_RMSNORM, RUN_KV_CACHE_UPDATE, ...
kv_cache base=0xB0000000 available=1
```

这样 RMSNorm 和 KV/GQA 都在 TCP `50052` 上由同一个 server 分发。

若临时仍使用旧 raw KV/GQA server，则 Orin 端使用：

```text
--fpga-kv-gqa-protocol raw-kv-gqa --fpga-kv-gqa-port 50053
```
