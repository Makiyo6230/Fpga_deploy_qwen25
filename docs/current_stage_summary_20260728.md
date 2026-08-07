# 当前阶段工作总结 2026-07-28

本文记录当前 `Fpga_deploy_qwen25` 仓库和本地 Vitis/Vivado 工程的阶段状态。当前目标不是最终性能优化，而是把 Qwen2.5 推理中的多个算子通过 TCP 下发到 FPGA runtime，并确认 PS runtime、PL IP、Orin Python client 能端到端工作。

重要边界：截至 2026-07-29，`rmsnorm,kv_gqa,lm_head,qkv_projection,attention_out_proj,residual_add,swiglu_mlp` 全模块命令已经能跑完并返回 JSON，但生成 token 为 `11`、response 为 `","`，与期望回答不一致。因此当前阶段应定义为“多模块调用链路 bring-up 跑通，数值正确性仍需按模块消融定位”，不能定义为全模块数值 sign-off。

## 1. 已跑通的本地工程

当前跑通的 Vitis workspace：

```text
D:\FPGA_PRO\llme_workspace
```

当前 Vitis app 源码目录：

```text
D:\FPGA_PRO\llme_workspace\qwen25_hw\src
```

当前 Vivado 工程：

```text
D:\FPGA_PRO\rmsnorm_axu9egkv_gqa_lmhead
```

当前 Git 仓库：

```text
D:\master\yan\LLM\code\Fpga_deploy_qwen25-github
```

本次已将 Vitis app 中同名、受维护的 `ps_runtime` `.c/.h` 文件同步回 Git 仓库：

```text
ps_runtime/src
ps_runtime/include
```

没有把 Vitis 自动生成的 `platform.c`、`lscript.ld`、BSP、Debug/Release 输出、bitstream、XSA、Vivado runs 等生成物放进仓库。

## 2. 当前板端启动状态

板端 runtime 启动后应看到：

```text
Qwen2.5 FPGA runtime TCP server started @ port 50052
```

网络当前通过 generic PHY fallback 跑通，典型日志：

```text
Start generic PHY link check
Generic PHY id: reg2=0x0022 reg3=0x1622
autonegotiation complete
link speed for phy address 1: 1000
Board IP: 192.168.8.190
```

如果新建 Vitis 工程后又出现：

```text
link speed for phy address 1: 0
```

需要把已修过的 BSP PHY 文件同步到新 BSP：

```text
D:\FPGA_PRO\llme_workspace\system_wrapper_wrapper\psu_cortexa53_0\standalone_psu_cortexa53_0\bsp\psu_cortexa53_0\libsrc\lwip211_v1_5\src\contrib\ports\xilinx\netif\xemacpsif_physpeed.c
```

该文件属于 Vitis 生成 BSP，不建议直接作为 `ps_runtime` app 源码管理。新建 workspace 时需要重新应用或做一个补丁脚本。

## 3. 已映射/可调用模块和地址

当前 IP registry 中可用模块：

```text
rmsnorm              base=0xA0000000 available=1
attention_out_proj   base=0xA0010000 available=1
residual_add         base=0xA0020000 available=1
qkv_projection       base=0xA0030000 available=1
kv_cache             base=0xB0000000 available=1
lm_head              base=0xA2000000 available=1
swiglu_mlp           base=0xA6000000 available=1
```

当前未接入或不可用模块：

```text
linear
attention
mlp
embedding
rope
gqa_repeat
qk_softmax
attention_value
silu
```

注意：Vivado Address Editor 里 `swiglu_mlp_0/s_axi_control` 必须分配到：

```text
0xA6000000 - 0xA600FFFF
```

之前出现过 `swiglu_mlp` 地址未分配，导致 PS runtime 虽然打印 `available=1`，但实际写寄存器会挂住。当前已按 `0xA6000000` 修复。

## 4. 可复现的 Orin 命令

建议当前端到端 bring-up 命令：

```bash
python -m orin_runtime.qwen2_generate_fpga \
  --model-path /home/nvidia/models/Qwen2.5-0.5B-Instruct \
  --device cuda:0 \
  --dtype float16 \
  --fpga-host 192.168.8.190 \
  --fpga-port 50052 \
  --fpga-modules rmsnorm,kv_gqa,lm_head,qkv_projection,attention_out_proj,residual_add,swiglu_mlp \
  --fpga-swiglu-mlp-layers all \
  --fpga-swiglu-mlp-max-rows 36 \
  --prefill-chunk-size 36 \
  --fpga-ping \
  --fpga-timeout 600 \
  --max-new-tokens 1
```

`--fpga-timeout 600` 建议保留。LM head 和 SwiGLU MLP 的数据量较大，默认短 timeout 容易在 Orin 侧报 `socket.timeout`。

## 5. 最近修复的问题

### 5.1 QKV unsupported opcode or driver

现象：

```text
RuntimeError: FPGA QKV projection failed: unsupported opcode or driver
```

原因：

```text
qkv_projection base 在运行时没有正确落到平台配置，wrapper 没有真正 active。
```

处理：

```text
同步 ps_runtime 源码和 include。
确认 fpga_platform_config.h 中 qkv_projection base = 0xA0030000。
确认 op_qkv_projection.c 使用 register wrapper。
```

板端正常日志：

```text
[QKV] register wrapper active base=0xA0030000
```

### 5.2 SwiGLU 地址未分配和寄存器写卡住

现象：

```text
[SwiGLU] program registers begin
```

或：

```text
[SwiGLU] program x begin offset=0x10
```

之后卡住。

原因：

```text
Vivado Address Editor 中 /swiglu_mlp_0/s_axi_control 未分配地址，或地址没有和 ps_runtime 的 0xA6000000 对齐。
```

处理：

```text
Address Editor 分配 /swiglu_mlp_0/s_axi_control 到 0xA6000000，Range 64K。
重新 Generate Bitstream，Export Hardware，更新 Vitis platform。
```

正常日志：

```text
[SwiGLU] program x done
[SwiGLU] program gate done
[SwiGLU] program up done
[SwiGLU] program down done
[SwiGLU] program out done
[SwiGLU] ap_start write done
[SwiGLU] ip done ctrl=0x0000000E
```

### 5.3 RMSNorm legacy driver 问题

RMSNorm 当前使用 legacy HLS driver 路径，已确认能跑通：

```text
[RMSNorm] legacy driver active base=0xA0000000 device=0
[RMSNorm] done ctrl=0x00000004 polls=5489
```

当前 `rows=36` 时会补齐到 fixed rows 36，地址区域：

```text
input  = 0x00200040
weight = 0x04200040
out    = 0x08200040
```

该路径暂时可用。后续如果换成 register wrapper，应保持同样的 TCP payload contract，避免 Orin 侧改动。

### 5.4 LM head full-prefill 重复运行

现象：

```text
max_new_tokens=1 时 LM_HEAD 被连续跑多次，每次返回 303904 bytes，整体非常慢。
```

处理：

```text
Orin 侧 qwen2_generate_fpga.py 的 run_prefill 在完整 prefill chunk 时使用 logits_mode="last"。
```

目的：

```text
只计算最后一个 prompt token 的 logits，避免对 36 行 hidden states 全部调用 LM head。
```

该修改已做过 Python 语法检查。

## 6. 仓库当前维护边界

建议保留在 Git 仓库：

```text
README.md
docs/
orin_runtime/
ps_runtime/src/
ps_runtime/include/
module/*/src, include, tb, hls, README
pl_ips/*.yaml
tools/*.tcl
tools/*.py
```

不建议提交：

```text
Vitis Debug/Release
Vitis BSP generated output
Vivado .runs/.gen/.sim/.cache/.hw
bit/xsa/elf
xsim wdb/wcfg/log
.backups
large trace datasets
```

当前 `.gitignore` 已加入常见仿真和备份输出：

```text
*.wdb
*.wcfg
.backups/
.metadata/
*.launch
```

## 7. 新建 Vitis 工程时的同步方法

1. 从 Git 仓库复制 runtime 源码：

```text
ps_runtime/src/*.c
ps_runtime/include/*.h
```

到新 Vitis app 的：

```text
<new_workspace>\<app>\src
```

2. 保留 Vitis 自动生成的 platform 和 linker 文件：

```text
platform.c
platform.h
lscript.ld
```

3. 如果使用 lwIP echo template，确保旧 `echo.c` 不再定义：

```text
start_application()
print_app_header()
transfer_data()
```

4. 如果 PHY 又连接不上，把已修版 `xemacpsif_physpeed.c` 覆盖到新 BSP 的同名路径。

5. 重新 Build Platform / BSP / Application。

## 8. 下一阶段建议

短期建议：

```text
1. 继续稳定 full multi-module max_new_tokens=1。
2. 为 QKV、SwiGLU、LM_HEAD 增加更细粒度的 board-side timing 和 payload size 日志。
3. 把 BSP PHY patch 做成 tools/patch_lwip_phy.ps1，减少新建 Vitis 工程时手工覆盖。
4. 将每个模块的单独 smoke test 固化到 tools/。
```

中期建议：

```text
1. 优化 LM_HEAD，避免 full-vocab payload 成为主要瓶颈。
2. 统一 op wrapper 的 register map 校验。
3. 增加 host/Orin 侧自动能力查询，避免 Python 端启用 unavailable IP。
4. 将 available=1 与 Vivado address map / xparameters 生成结果自动一致化。
```

当前阶段可以认为：

```text
Qwen2.5 Orin Python client -> TCP -> Zynq PS runtime -> PL IP 多模块调用链路 bring-up 已初步跑通。
全模块数值正确性尚未完成，需要继续做模块消融和 golden 对比。
```
