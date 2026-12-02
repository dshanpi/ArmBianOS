---
record_id: CR-2026-12-02-release-rebase-accessory-overlays
date: 2026-12-02
repository: armbianos
requirements:
  - REQ-ARMBIAN-REBASE-003
  - REQ-DSHANPI-OVERLAY-001
---

# 更新 Armbian 周更基线，按实际接线选择 A1 外设

## 需求与范围

将 `9ecad6294` 从 `v26.11.0-trunk.140` 重放到 [v26.11.0-trunk.151](https://github.com/armbian/build/releases/tag/v26.11.0-trunk.151)（`8a693725d`）。
该周更比旧标签多 146 个提交。旧定制的 34 个普通提交与 6 个合并提交均保留。
本轮外设变更只适用于普通 A1 和 A1-CM5 的 vendor 6.1；不改变 R1、Avaota A1 的板级选项。

## 业务逻辑

- A1 分开选择 IMX415 和 DSI 套件。HDMI 输入保留 RK628 及共用 CIF；不切换 HDMI/DP 输出。
- CM5 按 FPC4、FPC6、FPC7 选择 OV13850。任一路均恢复 CIF/ISP 后端，不启用其他插口。
- 屏幕选项同时恢复屏、背光、触摸。CM5 只启用 I²C9 的 GT911，保留 RTC、USB-C 和音频所在的总线。
- DTB 包提供 DTBO；BSP 提供本板菜单。新选项用完整文件名去掉扩展名作为 token，原 CM5 `pcie1` 保留。
  接线、使用与升级见[外设指南](../dshanpi-accessory-overlays.md)。

## 流程

```mermaid
flowchart TD
  A[核对 release 与原 A1 四个保护文件] --> B{源码门禁通过}
  B -->|否| X[保留旧分支并检查差异]
  B -->|是| C[选择本板 DTB 包及 BSP]
  C --> D{连接了可选外设}
  D -->|否| H[用基础 DTB 启动]
  D -->|是| E{本板清单及 DTBO 存在}
  E -->|否| R[核对包组和板卡 不改启动配置]
  E -->|是| F[备份配置并启用对应 token]
  F --> G{重启并应用 overlay}
  G -->|成功| I[只探测已启用的外设]
  G -->|应用失败| H
  H --> J[需要外设时修正配置再重启]
```

## 安全与失败分支

旧保护检查点 `347cd0f1f` 不在新历史中。仅在补丁等价且四文件与 `9a3ce1500` 一致后，
把祖先映射改为 `286cc6319`。不放宽门禁，不改历史记录。
使用 DSI 的系统升级时，先安装匹配的 DTB/BSP 并启用屏幕，再重启。
DTBO 缺失时 dspi-config 拒绝启用；手工填错文件名时 U-Boot 可跳过该项。
若 `fdt apply` 失败，启动脚本重新加载基础 DTB。可通过串口或离线修正 token。

## 测试报告

源码：重放结果 `b3fba3b64`，门禁映射 `fca8c7eab`，外设实现 `c43891cf6`。
旧 CM5 启动前缀兼容修复：`e87bf880c`。
厂商输入：[linux-rockchip 710b52bf](https://github.com/dshanpi/linux-rockchip/tree/710b52bf89794b837e03638605067e40b9754f85)。

| 类型 | 命令/检查 | 结果 | 证据 |
| --- | --- | --- | --- |
| Git 历史 | `git range-diff v26.11.0-trunk.140..9ecad6294 v26.11.0-trunk.151..b3fba3b64`；两段 `git rev-list --count --merges` | PASS | 34 对普通补丁等价；各有 6 个合并提交 |
| 源码隔离 | `bash .agents/skills/guard-dshanpi-a1-cm5/scripts/a1_cm5_gate.sh source .`；对照原始 `9a3ce1500` | PASS | 祖先映射有效；四个文件未改；CM5 保留独立内核命名 |
| 设备树输入 | 在厂商树应用每板的 `010`、`020` 补丁，按 patching_config 放置 DTSI 和 overlay，再用 `cc -E -x assembler-with-cpp` 展开 | PASS | A1 两组分别切换 6/8 个标签；CM5 三路各 10 个、屏 8 个。overlay 中每个 `okay` 目标都在基础树末次覆写为 `disabled` |
| 交付入口 | 对照两板 `overlays.tsv`、厂商 `dtbo-y`、`scripts/Makefile.dtbinst` 及 Armbian boot script | PASS | 六个 token 都有相应源文件、注册目标和启动查找路径；CM5 另保留 PCIe1 |
| 旧配置 | 对照 `.140` 的 `overlay_prefix=rk35xx` 与短 token `pcie1`；预处理新旧文件名对应的 DTS | PASS | CM5 专属的 `rk35xx-pcie1.dtbo` 使用原 PCIe1 源；去除末尾空行后两个预处理结果一致。无需重写旧启动配置 |
| 语法与治理 | Bash 5 对变更的板型、family 和门禁脚本逐个 `-n`；`git diff --check b3fba3b64..HEAD`；政策、暂存区卫生和 G14 门禁 | PASS | 本轮改动通过。整个 fork 对上游标签的检查仍报告两个未改动扩展的历史空白 |
| 构建与实板 | 内核、DTB/DTBO 二进制、镜像、启动、插拔和回滚 | NOT-RUN | 本轮只检查源码。11 月的 A1 镜像启动记录不适用于本候选 |

## 未完成项

下一次构建需检查两板 DTB 包与对应 DTBO 的实际合并。真机分别核对空载启动日志和接线后的采集、显示、背光与触摸。
CM5 还需核对三路相机及 DSI 同时启用；普通 A1 需确认 HDMI 输入独立工作。

## 交付影响

本次只交付本地源码候选。没有新镜像、DEB 或 APT 发布。旧镜像的默认行为不变。
发行时由 dshanpi-build 选用新的 DTB/BSP 包版本，固定成套依赖，并按 G12 交付匹配的 headers。
