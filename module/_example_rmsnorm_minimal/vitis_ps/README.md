# vitis_ps

这里放 PS 侧单模块测试 C 代码。

至少要体现：

```text
1. DDR buffer 怎么分配。
2. 输入/权重怎么写入 DDR。
3. cache flush / invalidate 怎么做。
4. HLS driver 怎么初始化。
5. AXI-Lite 寄存器怎么写。
6. ap_start / ap_done 怎么控制。
7. 输出怎么校验或传回 Orin。
```

