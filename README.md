# SSM4567 for HP Chromebook 13 G1 / Chell

基于 [coolstar/ssm4567](https://github.com/coolstar/ssm4567) 的 Windows KMDF 功放驱动修改版，当前版本 **1.0.2.7**。

支持 Chell 的双 Analog Devices SSM4567（`ACPI\INT343B`），需要兼容的 CoolStar Audio 主驱动。此项目只负责功放，不替换 AVS/DSP、NAU8825 或音频总线驱动。

已在 HP Chromebook 13 G1、Windows 10 19045 x64 上确认内置扬声器出声；完整兼容性与电源回归尚未完成。

## 主要修改

- 支持 ACPI UID 的 4/8 字节整数，保留长度与 UID 0/1 校验。
- 使用 SPB 原子序列读取寄存器，检查超时与短传输。
- 改善资源清理、电源错误处理及 callback idle 引用管理。
- 提供有界诊断和仅管理员可访问的只读接口。

## 构建

在配置好微软 MSVC、匹配 SDK/WDK 的 x64 开发环境中运行：

```powershell
.\scripts\build.ps1
```

目标：**Windows 10 x64 / KMDF 1.31 / Release**。构建脚本不安装或签名驱动；输出位于 `artifacts/unsigned-package/`。

源码包不含驱动二进制或签名证书。自行构建不等于普通 Windows x64 模式可加载，安装前必须完成包验证并采用合法签名方案。

## 文档

- [构建说明](docs/BUILDING.md)
- [安装与回滚](docs/INSTALLATION.md)
- [修改记录](docs/CHANGELOG.md)
- [诊断接口](docs/DIAGNOSTICS.md)
- [测试](docs/TESTING.md)
- [上传 GitHub / Fork](docs/GITHUB_UPLOAD.md)

## 来源与许可

上游基线：`8bb6d0e6145468d9f5aaea0135a1cf40ff9898d9`，见 [UPSTREAM.md](UPSTREAM.md)。本项目不是原作者正式发行版。

保留原 [LICENSE.txt](LICENSE.txt) 中的 Apache-2.0 / MS-PL 声明，以及 [Apache-2.0 全文](licenses/Apache-2.0.txt)。修改与署名说明见 [NOTICE.md](NOTICE.md)。
