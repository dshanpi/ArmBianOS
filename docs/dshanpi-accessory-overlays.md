# A1 / A1-CM5：只启用已连接的摄像头和 DSI 屏

vendor 6.1 的新 DTB 默认关闭外接摄像头和 1024×768 DSI 套件。无外设启动不需要配置。
HDMI、DP 和普通 A1 的板载 HDMI 输入不需要这些 overlay。

| 板卡 | 接入的外设 | overlay token |
| --- | --- | --- |
| A1 | IMX415 摄像头 | `dshanpi-a1-imx415` |
| A1 | DSI 屏、背光与 GT911 | `dshanpi-a1-panel-1024x768` |
| A1-CM5 | FPC4、FPC6 或 FPC7 上的 OV13850 | `dshanpi-a1-cm5-ov13850-fpc4`、`dshanpi-a1-cm5-ov13850-fpc6`、`dshanpi-a1-cm5-ov13850-fpc7` |
| A1-CM5 | DSI 屏、背光与 GT911 | `dshanpi-a1-cm5-panel-1024x768` |

**已有接屏或接相机的系统：**安装同一批次的本板 DTB 包和 BSP 后，在首次重启前选好外设。只靠 DSI 操作的设备尤其要先启用屏幕。
旧镜像没有这些 DTBO；单改启动配置不会改变旧 DTB 的默认值。

以 CM5 的 FPC6 为例：

```sh
dspi-config overlay list
sudo dspi-config overlay enable dshanpi-a1-cm5-ov13850-fpc6
```

只选实际接线的接口。需要屏幕或其他相机时，分别启用相应 token，再重启一次。
关闭外设用 `sudo dspi-config overlay disable <token>`，重启生效。
原 CM5 `pcie1` 选项仍用于切换 USB1/PCIe1，与屏幕和摄像头无关。
旧 CM5 系统若保留 `overlay_prefix=rk35xx`，新版 DTB 包也提供对应文件；升级后无需修改此前缀。

**没有 dspi-config 的开发镜像：**先确认本板 DTBO 位于 `/boot/dtb/rockchip/overlay/`。
备份 `/boot/armbianEnv.txt`，将完整 token 追加到已有的 `overlays=` 行，以空格分隔。保留原有选项；没有该行才新建。
不要写入 `user_overlays=`，也不要修改 `overlay_prefix=`。例如，仅连接普通 A1 屏幕时：

```ini
overlays=dshanpi-a1-panel-1024x768
```

若屏幕未亮，通过串口或 SSH 核对板型、token 和同名 DTBO。U-Boot 的 `fdt apply` 若失败，会恢复基础 DTB，
本次启动将不启用这些外设。修正或移除对应 token 后重启；必要时离线恢复已知可用的启动配置。
