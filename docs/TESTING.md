# 测试

## 用户态回归测试

```bash
python tools/test_uid_parser.py
```

需要 Python 3 和 GCC。脚本提取当前源码的 `ParseDeviceUID` 函数，以用户态 mock 验证 ACPI 输出边界、4/8 字节整数与 UID 范围。

GitHub Actions 运行相同测试，不构建或签名 KMDF 驱动，也不替代原机硬件测试。

## 使用状态

已在一台 HP Chromebook 13 G1 / Chell、Windows 10 19045 x64 上确认内置扬声器出声。完整兼容性与电源回归尚未完成，不作为量产稳定性保证。

原机测试建议从低音量开始；出现持续噪声、爆音或异常发热时停止播放并按 [安装与回滚说明](INSTALLATION.md) 处理。
