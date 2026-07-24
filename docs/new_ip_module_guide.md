# 新增 FPGA IP 模块接入与维护指南

本文说明在当前通用框架中，后续如何继续加入新的 FPGA IP 模块，并保持 Orin、
Zynq PS、Zynq PL、协议和测试文档的一致性。

当前已验证基线：

```text
Orin qwen2_generate_fpga.py
  -> OFQWNRQ1/OFQWNRP1 TCP runtime, port 50052
  -> ps_runtime/qwen_runtime_server/echo.c
  -> RUN_RMSNORM + RUN_KV_CACHE_UPDATE
  -> rmsnorm_layer0_prefill + qwen_kv_gqa_ddr
```

已联跑命令：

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

## 核心原则

后续模块都按这几条原则维护：

- 只把新模块接入通用工程，不直接改历史 bring-up 源工程。
- 默认使用同一个通用 TCP server：`OFQWNRQ1/OFQWNRP1` + opcode 分发。
- 不为每个新 IP 长期保留一个独立 raw TCP port；raw server 只作为临时 bring-up fallback。
- 每个 IP 都必须有 manifest、协议 payload、PS wrapper、Orin backend、测试命令和上板说明。
- 新模块先做单算子 smoke test，再接入完整 Qwen 流程。
- 在模块还只用于硬件链路验证时，可以先做 mirror path，不改变 PyTorch 模型语义。
- 一旦模块输出参与真实推理结果，必须和 Python golden reference 做误差检查。

## 目录职责

```text
configs/
  模型参数、buffer 和内存规划。

docs/
  架构、IP 接入规范、模块接入记录、上板步骤和维护指南。

module/
  多人协作投递区。新 IP 初次提交可以先放这里，集成确认后再整理到正式目录。

orin_runtime/
  Orin 侧完整 Qwen 推理入口、TCP client、协议 pack/unpack、模块 backend。

pl_ips/
  每个 HLS IP 的 manifest、README、寄存器、shape、dtype、地址和来源记录。

ps_runtime/qwen_runtime_server/
  当前可上板的通用 lwIP server。echo.c 负责 TCP/opcode，op_xxx.* wrapper 负责 IP 控制。

ps_runtime/src/
  长期 runtime 框架。模块稳定后，再从 bring-up echo.c 迁移到 op_xxx.c + fpga_runtime_dispatch()。

tools/
  本地 mock server、协议 smoke test、manifest 检查和辅助脚本。
```

## 新模块接入流程

### 1. 定义模块边界

先明确这个 IP 对应 Qwen2.5 的哪一段：

```text
QKV projection
RoPE
QK softmax
attention value
attention out projection
SwiGLU MLP
residual add
LM head
```

必须记录：

```text
输入 tensor shape/layout
输出 tensor shape/layout
dtype 和量化格式
是否按 layer_id 区分
是否依赖 position_id/cache_len/start_pos
最大 token 数或 row_count
权重是否常驻 DDR
是否会改变完整模型输出
```

模块命名优先沿用 `docs/qwen25_module_map.md`，避免同一个模块出现多套名字。

### 2. 登记 PL IP manifest

在 `pl_ips/` 下新增：

```text
pl_ips/<ip_name>.yaml
pl_ips/<ip_name>/README.md
```

manifest 至少包含：

```text
name:
top_function:
control_interface:
data_interfaces:
dtype:
shape:
registers:
memory_map:
ps_wrapper:
orin_backend:
source_reference:
```

如果必须直接写 AXI-Lite 寄存器，不走 Vitis HLS driver，必须把 register offset
写进 manifest 和 README。不要把寄存器偏移只留在某个临时 C 文件里。

结构检查：

```text
python tools/validate_ip_manifest.py pl_ips/<ip_name>.yaml
```

### 3. 分配 opcode 和协议 payload

通用协议头固定不变：

```text
request  = OFQWNRQ1 + request_id + opcode + flags + payload_bytes + reserved0 + payload
response = OFQWNRP1 + request_id + status + payload_bytes + hw_time_us + total_time_us + payload
```

新增模块时同步更新：

```text
orin_runtime/protocol.py
ps_runtime/include/fpga_protocol.h
docs/qwen25_module_map.md
```

`protocol.py` 中为模块新增 payload header 和 pack/unpack 函数，例如：

```python
FOO_PAYLOAD_HEADER = struct.Struct("<IIII")

def pack_foo_payload(...):
    header = FOO_PAYLOAD_HEADER.pack(...)
    return header + input_payload + weight_payload
```

payload 设计规则：

- 所有整数默认 little-endian `u32/u64`。
- BF16 数据统一用 `uint16 little-endian`。
- 请求 payload 中写清 `shape`、`bytes`、`flags`，不要靠双方猜固定长度。
- 响应 payload 中先放小 header，再跟可变长度数据。
- 错误时 response status 非 OK，payload 放短错误信息。
- 不复用已有 opcode，不把两个语义不同的模块塞进同一个 opcode，除非该 IP 本身就是融合模块。

### 4. 写 Orin backend

每个模块在 `orin_runtime/` 下新增或扩展 backend：

```text
orin_runtime/<module>_backend.py
```

backend 负责：

```text
检查 torch tensor shape/dtype
把 tensor 转成 wire dtype
调用 FpgaRuntimeClient
解析 response payload
把结果转回 torch tensor
记录 hw_time_us / total_time_us / wire_bytes
```

如果模块需要接进完整模型入口，还要更新：

```text
orin_runtime/qwen2_generate_fpga.py
```

至少修改：

```text
SUPPORTED_FPGA_MODULES
parse_args()
configure_fpga_backends()
对应 decoder_layer/qwen2_forward 调用点
metadata 输出
```

接入点要谨慎：

- RMSNorm 这类替换模块：输出直接替换 PyTorch 结果。
- KV/GQA mirror 这类 bring-up 模块：可以只把数据发到板端，本地 PyTorch 仍保持权威结果。
- Attention/MLP 子图模块：必须先和 Python golden 对齐，再让输出参与后续推理。

### 5. 接入 PS 通用 server

当前上板联跑优先接入：

```text
ps_runtime/qwen_runtime_server/echo.c
```

新增模块时在 `echo.c` 中只补协议和分发：

```text
#define QWEN_OP_RUN_xxx
payload struct
最大 request/response payload size
process_xxx()
process_request() 分发
print_app_header() 打印支持的 opcode
```

同时新增对应 wrapper：

```text
ps_runtime/qwen_runtime_server/op_xxx.c
ps_runtime/qwen_runtime_server/op_xxx.h
```

`op_xxx_run()` 负责：

```text
拷贝/整理输入 buffer
Xil_DCacheFlushRange()
写 AXI-Lite 寄存器或调用 HLS driver setter
ap_start
poll ap_done
Xil_DCacheInvalidateRange()
读取输出和 status
返回 hw_time_us
```

常见错误：

- 新 `echo.c` 和旧 raw server 同时参与编译，导致 `start_application()` 重名。
- Vitis app 里忘记排除旧 raw server，板端仍然跑旧协议。
- `payload_bytes` 最大值没有更新，导致大 payload 被拒绝。
- 只 flush 输入，不 invalidate 输出。
- AXI-Lite base address 和 Vivado Address Editor 不一致。
- debug buffer 按最大 cache_len 返回，超过实际分配大小。

### 6. Vitis 工程维护方式

通用 server 的 Vitis app 应该保持如下结构：

```text
src/
  echo.c                    通用 TCP runtime server，只做协议和 opcode 分发
  op_rmsnorm_legacy.c/h     RMSNorm legacy IP wrapper
  op_kv_gqa_ddr.c/h         KV/GQA IP wrapper
  op_xxx.c/h                后续新增 IP wrapper
  main.c                    lwIP main，保留
  platform*.c               保留
  si5324.c / iic*.c         按板卡保留
```

旧 raw 文件应删除或从 build 中 exclude：

```text
lwip_rmsnorm_raw_server.c
lwip_kv_gqa_raw_server.c
其它单算子 raw server
```

`main.c` 一般不用改，只要它仍调用：

```c
print_app_header();
start_application();
transfer_data();
```

每次换 XSA 后检查：

```text
xparameters.h 中 IP device id/base address 宏
Vitis generated driver header
Address Editor 中 AXI-Lite base
PL DDR / PS DDR address range
```

### 7. 增加本地 mock 和 smoke test

每个新 opcode 都应先在本地 mock server 中模拟：

```text
tools/qwen_runtime_rpc_server.py
```

再写一个最小 smoke test：

```text
tools/test_runtime_<module>.py
```

或把它并入链路测试：

```text
tools/test_runtime_rms_kv_gqa_chain.py
```

推荐验证顺序：

```text
1. python -B -m orin_runtime.qwen2_generate_fpga --help
2. python tools/validate_ip_manifest.py pl_ips/<ip_name>.yaml
3. 本地 mock server 单算子 smoke test
4. 板端单算子 smoke test
5. 板端链路 smoke test
6. 完整 Qwen 入口跑短 prompt
7. 增大 prompt/token 数，验证 chunk 和 cache 边界
```

### 8. 文档和状态更新

每接入一个模块，至少更新：

```text
README.md
orin_runtime/README.md
ps_runtime/README.md
ps_runtime/qwen_runtime_server/README.md
docs/<module>_integration.md
pl_ips/<ip_name>.yaml
pl_ips/<ip_name>/README.md
```

文档里要写清：

```text
当前是否已上板验证
板端使用哪个 XSA/Vitis app
Orin 命令
TCP 协议/opcode
shape/dtype 限制
地址和寄存器
已知限制
fallback/raw 模式是否仍保留
```

## 维护检查清单

提交前检查：

```text
没有修改历史参考工程，除非明确需要同步源工程
没有提交 __pycache__ 或 .pyc
新增 IP manifest 能通过 validate_ip_manifest.py
qwen2_generate_fpga.py --help 正常
本地 mock server smoke test 正常
README 和模块文档已更新
板端串口能打印新 opcode
Orin metadata 能看到新模块 summary/timing
```

上板失败时按这个顺序定位：

```text
PING 是否通
opcode 是否进入正确 process_xxx()
payload_bytes 是否等于预期
shape/bytes/flags 是否被 PS 拒绝
AXI-Lite base address 是否正确
IP ap_done 是否置位
status/output buffer 是否 invalidate
Orin 端是否按 BF16 little-endian 解码
```

## 从 bring-up server 迁移到长期 runtime

`ps_runtime/qwen_runtime_server/echo.c` 加同目录 `op_xxx.*` 是当前最直接、最稳的上板 bring-up server。
当多个模块都稳定后，再把模块迁移到长期框架：

```text
ps_runtime/include/op_xxx.h
ps_runtime/src/op_xxx.c
ps_runtime/src/fpga_runtime.c
ps_runtime/src/fpga_tcp_server.c
```

迁移目标：

```text
echo.c 中的 process_xxx() -> fpga_runtime_dispatch()
qwen_runtime_server/op_xxx_run() -> ps_runtime/src/op_xxx_run()
wrapper 局部静态 buffer          -> fpga_buffers.c 统一管理
wrapper 硬编码 base address      -> ip_registry.c / xparameters.h 宏
```

迁移完成前，不要删除已上板验证过的 `qwen_runtime_server/echo.c`，它是回归测试基线。

## 推荐后续接入顺序

结合当前 `rmsnorm,kv_gqa` 已联跑状态，后续建议：

```text
1. RoPE 或 QKV Projection：验证 attention 前半段数据布局。
2. QK Softmax：验证 mask、scale、seq_len 边界。
3. Attention Value：验证 repeated KV 与 value matmul。
4. Attention Out Projection + Add：形成 attention 子图。
5. SwiGLU MLP：形成 MLP 子图。
6. RUN_QWEN_LAYER：PS 侧调度单层。
7. RUN_DECODE_ONE_TOKEN：把 decode 热路径收敛到板端。
```

每一步都保持一个可回退的完整 Qwen 命令，确保新 IP 的接入不会破坏已跑通的
RMSNorm + KV/GQA 基线。
