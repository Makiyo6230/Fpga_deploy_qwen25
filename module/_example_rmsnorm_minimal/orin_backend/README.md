# orin_backend

这里放 Orin 侧 Python FPGA backend。

至少要体现：

```text
1. 如何把 torch tensor 转成 FPGA 协议需要的 dtype/layout。
2. payload 怎么打包。
3. 通过 TCP/UDP 如何发送给 PS。
4. FPGA 输出如何转回 torch tensor。
5. 如何通过参数选择这个模块走 FPGA。
```

