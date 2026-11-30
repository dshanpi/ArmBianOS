---
record_id: CR-2026-11-30-a1-csi3-camera-option
date: 2026-11-30
repository: armbianos
requirements:
  - REQ-A1-CAMERA-004
---
# 原版 A1 CSI3 可选 OV13850

## 需求与范围

给原版 DshanPI A1 的 Noble GNOME 用户提供可选的 CSI3 相机路由。覆盖板级 profile 与 OV13850 叠加层源代码。

## 业务逻辑

板级清单声明 token、对应 DTBO 与 CSI3 映射。新包显式启用后，叠加层关闭同一接口的 IMX415，启用 OV13850 的四通道连接。普通升级仅提供清单。

## 流程

```mermaid
flowchart TD
 A[读取原版 A1 清单] --> B[核对 DTBO]
 B --> C[用户选择相机]
 C --> D[重启并应用 CSI3 路由]
 B -->|缺少 DTBO| E[退出]
```

## 安全与失败分支

正式编排只在原版 A1 有效，针对基线 DTB 做离线合并和双向端点检查。匹配失败时阻止包进入签名发布。

## 测试报告

| 类型 | 命令/检查 | 结果 | 证据 |
| --- | --- | --- | --- |
| static | a1_cm5_gate.sh source、fdtoverlay、fdtget | PASS | 原镜像基线已验证新旧节点状态、四通道与端点 |
| hardware | 正式升级后的重启、采集和回滚 | NOT-RUN | 随发行计划记录 |

## 未完成项

新包的签名发布、原机升级、回滚和重启结果在编排仓库维护。

## 交付影响

只变更原版 A1 的附加板级文件，编排脚本使用固定提交的 DTS 和 profile 构建对应版本。
