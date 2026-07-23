# 06 KV Cache Update 模块

对应框架入口：`op_kv_cache.*` / `FPGA_OP_RUN_KV_CACHE_UPDATE`。

必须写清 layer_id、token_offset、cache layout、K/V cache DDR 地址计算规则。当前模型每层每 token 约 512 bytes，24 层约 12 KiB/token。

