# PS 端固件架构与模块职责映射手册 (llm_app/src)

本目录为运行在 Zynq UltraScale+ (AXU9EGB) Cortex-A53 上的纯裸机 (Standalone) 推理调度器固件源码。

---

## 一、系统架构分层总览

固件在逻辑上严格划分为五个职责层，各层单向调用，杜绝循环依赖：

```text
               ┌────────────────────────────────────────────────────────┐
  Layer 5      │                   main.c (上电入口)                    │
  (Application)└───────────────────────────┬────────────────────────────┘
                                           │
               ┌───────────────────────────▼────────────────────────────┐
  Layer 4      │           fpga_inference_scheduler.c/.h                │
  (Scheduler)  │           fpga_runtime.c/.h (24层状态机)                │
               └───────────┬───────────────────────────────┬────────────┘
                           │                               │
               ┌───────────▼─────────────┐   ┌─────────────▼────────────┐
  Layer 3      │   op_*.c (12个算子封装)   │   │  fpga_buffers.c (内存池) │
  (Operators)  │   ip_registry.c (IP表)  │   │  sd_weight_store.c (SD卡)│
               └───────────┬─────────────┘   └─────────────┬────────────┘
                           │                               │
               ┌───────────▼───────────────────────────────▼────────────┐
  Layer 2      │   fpga_tcp_server.c (lwIP) / fpga_protocol.h           │
  (Transport)  │   fpga_model_memory_map.h (物理地址映射)                │
               └───────────────────────────┬────────────────────────────┘
                                           │
               ┌───────────────────────────▼────────────────────────────┐
  Layer 1      │   si5324.c / i2c_access.c / iic_phyreset.c / sfp.c     │
  (BSP Drivers)│   platform_zynqmp.c (时钟与 Cache 控制)                 │
               └────────────────────────────────────────────────────────┘
```

---

## 二、源码文件分类与归属索引

### 1. 推理调度与生命周期管理 (Scheduler Core)
负责维护单请求生命周期、区分 Prefill 与 Decode 阶段、驱动 24 层 Qwen 循环：

| 文件名 | 职责说明 | 关键接口 / 状态 |
|---|---|---|
| `main.c` | 固件总入口，完成外设初始化、lwIP 协议栈挂载，进入 `transfer_data` 事件轮询 | `main()` |
| `fpga_inference_scheduler.c/.h` | 单请求状态机实现，驱动 Prefill 与 Decode 推进 | `fpga_sched_step()`, `fpga_sched_start_generate()` |
| `fpga_runtime.c/.h` | Opcode 总分发入口与 24 层完整执行流 (`qwen_layer_execute_token`) | `fpga_runtime_dispatch()`, `qwen_layer_execute_token()` |
| `echo.c` | TCP 回显与联通性辅助调试 | `echo_init()` |

---

### 2. 内存映射与权重管理 (Memory & Model Weights)
负责 PS DDR、PL DDR 的静态地址安全隔离与 SD 卡 FatFs 权重管线：

| 文件名 | 职责说明 | 关键接口 / 地址 |
|---|---|---|
| `fpga_model_memory_map.c/.h` | PS DDR 模型权重、RoPE 查找表、KV Cache 物理基地址权威定义 | `FPGA_MODEL_SHARED_BASEADDR` (0x40000000) 等 |
| `fpga_buffers.c/.h` | 静态乒乓缓冲区切片与边界保护检查 (`activation_a/b`, `workspace`, `output`) | `fpga_buffer_slice()`, `fpga_flush_buffer()` |
| `sd_weight_store.c/.h` | 基于 FatFs 从 SD 卡读取各层二进制权重写入固定 PS DDR，支持 Preload | `sd_weight_store_preload_all()`, `sd_weight_store_get_layer()` |
| `lscript.ld` | GCC Linker 脚本，严格划分 PS 代码段、堆栈与 DDR 权重保留区 | 保护 0x40000000 后的权重段免遭覆盖 |

---

### 3. 硬件算子 HLS 寄存器封装 (HLS IP Operators)
负责为各 AXI-Lite 控制的 HLS 算子填充输入指针、矩阵参数、触发启动并等待中断/轮询完成：

| 文件名 | 对应硬件模块 | 关键封装函数 |
|---|---|---|
| `ip_registry.c/.h` | 硬件 IP 物理基地址注册表 | `fpga_ip_init()`, `fpga_ip_get()` |
| `op_embedding.c/.h` | Module 01: 词嵌入查找 (Embedding) | `op_embedding_run()` |
| `op_rmsnorm.c/.h` | Module 03: 均方根归一化 (Input, Post, Final) | `op_rmsnorm_run()` |
| `op_qkv_projection.c/.h` | Module 04: QKV 线性投影 | `op_qkv_projection_run()` |
| `op_rope.c/.h` | Module 05: 旋转位置编码 (RoPE) | `op_rope_run()` |
| `op_kv_cache.c/.h` | Module 06: PL DDR KV Cache 写入与 Bridge 维护 | `op_kv_cache_run()` |
| `op_gqa_repeat.h` | Module 07: GQA 键值复用辅助定义 | - |
| `op_qk_softmax.c/.h` | Module 08: QK Softmax + Value 乘加 | `op_qk_softmax_run()` |
| `op_attention_out_proj.c/.h`| Module 10: Attention 输出投影 | `op_attention_out_proj_run()` |
| `op_add.c/.h` | Module 11: 残差相加 | `op_add_run()` |
| `op_swiglu_mlp.c/.h` | Module 13: SwiGLU 前馈神经网络 (FFN) | `op_swiglu_mlp_run()` |
| `op_silu.c/.h` | Module 13 备用: SiLU 激活函数 | `op_silu_run()` |
| `op_lm_head.c/.h` | Module 16: LM Head 线性分类与 Argmax 采样 | `op_lm_head_run()` |
| `op_linear.c/.h` 等 | 早期单算子测试桩 (保留用于对比验证) | - |

---

### 4. 通信传输与协议序列化 (Transport & Protocol)
负责与 Orin 端建立 RAW TCP 长连接、解析二进制帧头、封装应答：

| 文件名 | 职责说明 | 关键常量 / 结构体 |
|---|---|---|
| `fpga_tcp_server.c` | lwIP TCP Server 回调实现 (`recv_callback`, `sent_callback`, `err_callback`) | `fpga_tcp_server_start()` |
| `fpga_protocol.h` | 通信帧魔数与 Opcode 声明 | `FPGA_OP_RUN_GENERATE = 104` 等 |
| `fpga_status.h` | 跨端统一状态码与错误码定义 | `FPGA_STATUS_OK`, `FPGA_STATUS_MODEL_NOT_READY` 等 |
| `fpga_platform_config.h` | 板卡静态 IP (192.168.8.190)、MAC、服务端口 (50052) | - |

---

### 5. 板级支持驱动 (BSP & Hardware Drivers)
底层的硬件外设复位、锁相环时钟发生器及平台缓存驱动：

| 文件名 | 控制外设 | 作用说明 |
|---|---|---|
| `si5324.c` | Si5324 时钟发生芯片 | 初始化高性能低抖动参考时钟 |
| `i2c_access.c` | Cadence I2C 控制器 | PS 端 I2C 总线读写通用接口 |
| `iic_phyreset.c` | I2C GPIO 扩展芯片 | 复位板载千兆以太网 PHY 芯片 |
| `sfp.c` | SFP 光口/千兆网口 | 链路建立与速率自适应协商 |
| `platform_zynqmp.c/.h` | ARM Cortex-A53 平台 | 启用 L1/L2 Cache、MMU 与 GIC 中断控制器 |
