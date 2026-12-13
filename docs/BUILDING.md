# 构建 / Building

## 支持范围

已验证 **Release | x64**。历史 Win32/Debug 配置从上游保留，但本项目没有验证它们；INF 只匹配 NTAMD64，现代 WDK 不支持旧 x86 内核目标。不要把“解决方案有配置”误认为所有架构均受支持。

目标 `_NT_TARGET_VERSION=0x0A000008`（Windows 10 2004 基线）、KMDF 1.31。原机 Windows 10 19045 已具备该框架。不能把更高版本 SDK 的默认框架版本直接套给目标机。

## 官方工具链

1. 从 Microsoft Learn 获取支持的 VS/MSVC、SDK/WDK 组合，SDK 与 WDK build number 必须匹配。
2. 或使用微软完整 EWDK（包含 Build Tools/SDK/WDK），不要混入第三方复制的 kernel headers/libs。
3. 参考本项目测试组合：EWDK 28000.3231、VS Build Tools 18.8.3、MSVC 19.51.36252。

- <https://learn.microsoft.com/windows-hardware/drivers/download-the-wdk>
- <https://learn.microsoft.com/windows-hardware/drivers/develop/building-a-driver>

例如挂载 EWDK 为 `X:`，在命令提示符执行：

```bat
call X:\BuildEnv\SetupBuildEnv.cmd amd64
call X:\BuildEnv\SetupVSEnv.cmd
powershell.exe -NoProfile -File scripts\build.ps1
```

若使用其他 EWDK，初始化命令以该 ISO 的说明为准。构建脚本不含固定开发机路径，也不改宿主配置。

## 输出与核查

- `artifacts/unsigned-package/ssm4567.inf / .sys / .cat`。
- `artifacts/build-logs/ssm4567-build.txt / .binlog / exit-code.txt`。
- `artifacts/package-SHA256.txt`。

用 WDK InfVerif / Inf2Cat、dumpbin 检查 INF、目标 OS、AMD64/Native PE 和 KMDF；以实际日志为准。匹配原机 19045 可用 Inf2Cat 的 `10_VB_X64`，运行前核对当前版本工具 `/help`。

`Inf2CatUseLocalTime=true` 避免当地日期跨午夜但 UTC 尚未跨日时被判为未来日期；不修改系统日期。项目 INF/资源版本为 1.0.2.7，StampInf 将日期更新为构建日，所以每次重建的文件哈希可能不同。

Release x64 `/W4 /WX`，不全局屏蔽警告。自动部署和自动签名禁用。构建不需要在开发机启用 TESTSIGNING、安装驱动或导入证书。

## 签名

仓库只提供源码，不带公共测试证书、私钥、PFX 或已签包。每位开发者须使用自己的合法签名流程。自签不等于微软生产签名，普通 Windows x64 加载策略可能拒绝。

若自行测试签名：完成最终 SYS 签名后重新生成 CAT，再签 CAT。不能改 INF/SYS 后复用旧 CAT；不能把 SYS 无嵌入签名直接等同整个 catalog-only 包未签名，应同时检查成员和内核策略。

不要把密钥或证书密码放 Git/GitHub Actions，参考 [INSTALLATION.md](INSTALLATION.md) 与 [SECURITY.md](../SECURITY.md)。

## 自动测试

GitHub Actions 仅在 Linux 跑 `tools/test_uid_parser.py` 的用户态 parser mock，不产生 KMDF 驱动，不签名，不进行硬件验证。WDK 全构建仍需 Windows 官方环境。
