---
record_id: CR-2026-11-25-upstream-release-rebase
date: 2026-11-25
repository: armbianos
requirements:
  - REQ-ARMBIAN-REBASE-002
---

# 将 DShanPI 定制重放到 Armbian 最新发布标签

## 需求与范围

按 [G14](../../DELIVERY_POLICY.md) 将上一轮候选 `905f8311cf5eba9fb5e130fde49e9165b863df40`
重放到 [v26.11.0-trunk.140](https://github.com/armbian/build/releases/tag/v26.11.0-trunk.140)
（`fccff8066590a64dcbad9d8938abf8280b15d941`）。这是 2026-11-25 核对的 GitHub Latest 周更发布，不是季度稳定版。
仅交付本地候选 `rebase/v26.11.0-trunk.140`。不改旧分支、PR #14 或远端引用。

## 业务逻辑

- 新标签比旧上游基点 `5d0679d30533efdd32f421aaad2a98363cb9733d` 多 647 个提交。
  用 `git rebase --rebase-merges --onto v26.11.0-trunk.140 5d0679d30` 重放 32 个普通提交和 6 个合并提交。
- 两次冲突均在 `rk35xx.conf`。其他板使用上游的新 overlay 前缀；A1/CM5 的 `vendor` 保留原 `rk35xx` 前缀、
  `dshanpi/linux-rockchip` 的 `rk-6.1-rkr5.1` 分支及独立内核配置和补丁层。
  保留 CM5 的 DTB、包命名空间及 DDR v1.09、BL31 v1.20、BL32 v1.06 板级配置；A1 的同组 blob 版本不变。
- 四个 A1 保护文件与原始基线 `9a3ce1500ea7d149dabd64247afea21cde920ed9` 逐字一致。
  门禁祖先检查从上一轮的 `5d7f1a8f1` 映射到本轮的 `347cd0f1f7c522cf69e3e19bd3fdc09fa9e8a6f2`。
- 四板的 DShanPI profile 和发行扩展保留。共享代码保留 CM5 的 APT 索引回退和 headers 的 BTF ABI 检查。
  标签将 Ubuntu Jammy 降为 EOS；保留上游的发行版查找行为。

## 流程

```mermaid
flowchart TD
  A[旧候选通过源码门禁] --> B[核对新标签并创建独立分支]
  B --> C[保留合并结构进行重放]
  C --> D{冲突是否能同时保留上游行为和板卡约束}
  D -->|能| E[限定板卡覆盖并核对四个保护文件]
  D -->|不能| X[保留旧分支并停下评估]
  E --> F{源码与交付门禁通过}
  F -->|通过| G[交付本地候选供编译和刷机]
  F -->|失败| X
```

## 安全与失败分支

- 标签不匹配时停止，允许重新查询和 fetch；不移动旧分支和历史标签。
- 保护文件不匹配时停止。仅在证明四文件与原基线一致后更新祖先检查点。
- 整个 fork 对标签的空白检查有两处历史文件告警：`dshanpi-camera.sh` 和 `rockchip-multimedia.sh`。
  二者与旧候选一致；本轮不修改它们。

## 测试报告

源码候选：`73895ef32583a7c98ceb9c539bfab712d6064138`。记录提交只增加本文。

| 类型 | 命令/检查 | 结果 | 证据 |
| --- | --- | --- | --- |
| static | `git rev-list --left-right --count v26.11.0-trunk.140...72fe2b331`；`git range-diff 5d0679d30..905f8311c v26.11.0-trunk.140..72fe2b331` | PASS | 重放结果落后 0、领先 38；保留 6 个合并提交 |
| static | `git diff --exit-code 9a3ce1500 HEAD -- <四个保护路径>`；源码门禁 `a1_cm5_gate.sh source "$PWD"` | PASS | 四文件一致；新检查点是候选祖先；CM5 隔离门禁通过 |
| static | `python3 tools/check-delivery-policy.py`；`python3 tools/check-repository-hygiene.py`；`python3 tools/check-change-record.py --base 72fe2b331` | PASS | 政策、Git index 与变更记录门禁通过 |
| static | 用 Bash 5 执行相关 shell/config 的 `bash -n`，以及检查本轮冲突修复和暂存区的 `git diff --check` | PASS | Bash 3.2 无法解析标签自带的 headers 脚本；框架入口要求 Bash 5 |
| static | `git diff --check v26.11.0-trunk.140..HEAD` | FAIL | 仅上述两个历史文件的尾随空白；两文件与 `905f8311c` 一致 |
| software / build / hardware | 自动测试、构建、刷机、实板功能、升级与回滚 | NOT-RUN | 本次只做源码 rebase 和静态核对 |

## 未完成项

用新候选重新构建和验证四板。A1/CM5 核对启动、DTB、overlay、GPU、无线、显示、USB 及 headers/DKMS。
R1 的 PCIe overlay 用 `overlays=dshanpi-r1-disable-pcie`，同时检查串口；Avaota A1 核对上游新分区默认值和 AIC8800 Wi-Fi/蓝牙。
上一轮在板上通过的项目不计入本轮结果。

## 交付影响

不生成或发布 DEB、APT 或镜像；不修改 `dshanpi-build` 或 `dspi-config`。
后续发行应固定本轮被验证的源码及精确包集，并按 G12 验证配套 headers。
