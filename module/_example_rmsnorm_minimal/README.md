# RMSNorm 模块提交示例

这是一个最小示例目录，用来说明同学提交模块 PR 时每类文件应该放在哪里。

正式 RMSNorm 模块仍然应该提交到：

```text
module/03_rmsnorm_shared/
```

## 推荐目录

```text
_example_rmsnorm_minimal/
├── README.md
├── manifest.yaml
├── hls/
│   └── README.md
├── ip_repo/
│   └── README.md
├── vivado/
│   └── README.md
├── vitis_ps/
│   └── README.md
├── orin_backend/
│   └── README.md
├── tests/
│   └── README.md
└── reports/
    └── README.md
```

## 这个例子表达的意思

```text
hls/           放 HLS C/C++ 源码和 testbench。
ip_repo/       放 Vitis HLS export_design 导出的 Vivado IP repository。
vivado/        放单模块 Vivado 连接说明、地址表、截图或工程脚本。
vitis_ps/      放 PS 侧单模块测试 C 代码。
orin_backend/  放 Orin 侧 Python FPGA backend。
tests/         放测试向量路径、golden 对比脚本、误差阈值说明。
reports/       放 HLS/Vivado 报告。
```

如果某一类文件暂时没有，也要在对应 README 里写清楚原因，例如“当前只完成 HLS C simulation，尚未导出 IP”。

