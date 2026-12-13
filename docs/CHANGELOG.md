# 修改记录

以下版本为社区修改，不是上游正式发行。

## 1.0.2.7

- 单字节寄存器读使用 `IOCTL_SPB_EXECUTE_SEQUENCE` 原子 write/read 序列。
- 保留 2 秒超时和短传输检查。

## 1.0.2.6

- 增加仅 SYSTEM/管理员可访问的只读诊断接口。
- 通过电源管理队列读取固定寄存器及状态，不允许用户写寄存器。

## 1.0.2.5

- 增加 callback、电源和寄存器状态诊断。
- 修正设备注册表键的 parent assignment。

## 1.0.2.4

- 支持 4/8 字节 ACPI integer。
- 校验完整返回长度及全部 64 位值，UID 仅允许 0/1。

## 1.0.2.3

- 增加早期初始化标记及服务 Parameters 诊断记录。

## 1.0.2.2

- 分离有界 UID parser，增加拒绝阶段码和安全快照。

## 1.0.2.1

- 改善资源缺失、I/O 超时、短传输、清理和失败关断处理。
- 增加输入校验、PASSIVE 执行上下文与 callback idle 引用管理。
- 移除不需要的 PortCls/用户态 CRT 依赖，保持 callback ABI。

## 来源

基于 coolstar/ssm4567 提交 `8bb6d0e6145468d9f5aaea0135a1cf40ff9898d9`。保留 Apache-2.0 / MS-PL 及原作者声明，未复制 Linux GPL 驱动实现。
