# 源码与实验基线

这次整理以 TB710FU 的 PL93 工作目录为来源。设备上游的 11 月 27 日提交、11 月 28–30 日本机新增的改动、以及每次实际启动的候选，分属不同阶段。设备仓、UniXNU 框架和 UEFI 各有独立的版本历史。

| 项目 | 本次对照的版本 |
| --- | --- |
| TB710FU 设备配置与既有移植记录 | [limingerf/UniXNU-tb710fu · 9308774](https://github.com/limingerf/UniXNU-tb710fu/tree/930877449aee3f875202dba06dc56e7a6af4bf17) |
| UniXNU 框架和 macOS profile | [UniXNU · 0c1bac3](https://github.com/UniXNU/UniXNU/tree/0c1bac3d51a3009dca1708b15a5198f4b43d057a) |
| UEFI 基线 | [uefi-sheng · 66421cb](https://github.com/UniXNU/uefi-sheng/tree/66421cb7bb5694843aec8de1ca3d1de4c20cca38) |

## 后摄帧格式

[RearCameraFrame.c](../components/rear-camera/RearCameraFrame.c) 读取 MIPI 打包的 RGGB10，按调用者提供的行距取出有效像素。每个 2 × 2 Bayer 单元生成一个 BGRA 像素，并用调用者传入的显示时刻和帧时长生成 Core Media 样本。测试既检查带行填充的小幅彩色图案，也将 4208 × 3120 合成帧转换为 2104 × 1560。该入口接收内存中的数据，传感器上电、取帧和应用预览另需实机验证。[主机测试](../tests/rear_camera_test.c)

## USB-C 与蓝牙

[QcomUcsi.h](../components/ucsi/QcomUcsi.h) 实现单连接器 UCSI 状态处理，输入为协议消息和定时事件。测试在内存中模拟两种缓冲区格式的回复，检查连接状态变化。真实 USB 主机的外设枚举另列在验收表。保留同目录的 BSD-2-Clause-Patent 许可证。[主机测试](../tests/ucsi_test.cpp) · [上游 QcomDwc3](https://github.com/UniXNU/QcomDwc3/tree/e4efe95c903a737e0f5955e5b50a8fb4d2a7d718) · [许可](../components/ucsi/QcomUcsi.LICENSE)

[蓝牙串口组件](../components/bluetooth/)保留 HCI H4 和串口收发逻辑。主机测试使用内存字节流，覆盖范围与平板实测的 BLE 广播、系统配对和断线重连分别记录。[测试入口](../tests/bluetooth_serial_test.c) · [设备侧 HCI 基线](https://github.com/limingerf/UniXNU-tb710fu/tree/930877449aee3f875202dba06dc56e7a6af4bf17/package/Tb710fuBluetooth)

## Wi-Fi 重连候选

[ath12k 补丁](../patches/ath12k-wifi/station-reconnect.patch)调整虚拟接口（vdev）的运行状态记账，避免更换信道上下文时重复启动。这里保留对 `core.h` 和 `mac.c` 的内层差异。已在 Linux stable `v7.0.14` 的 `drivers/net/wireless/ath/ath12k` 目录运行 `git apply --check`。macOS 实机联网仍待验证。[Ath12kWifi 的源码锁](https://github.com/UniXNU/Ath12kWifi/blob/28de7b91d7a880682b777e0e3564245a99dbc3f5/tools/source-lock.json) · [许可](../patches/ath12k-wifi/LICENSE)

## GICv3 中断

[ArmCpu 补丁和头文件](../patches/armcpu/)将 LPI 中断编号从原有中断分发路径区分出来。主机测试遍历 24 位中断编号，验证分界和处理器注册。应用补丁的目标是下列固定版本的 ArmCpu.cpp；配套头文件放在 ArmCpu.cpp 同目录。该测试不测量设备端 Wi-Fi DMA 或实际中断传递。[主机测试](../tests/armcpu_lpi_test.cpp) · [ArmCpu 基线](https://github.com/UniXNU/ArmCpu/tree/d90e457b8392623853ec85c860feef546c767621) · [许可](../patches/armcpu/LICENSE)

## 显示与图标

[AdrenoMetal 候选补丁](../patches/adreno-metal/)调整 IOSurface 纹理行对齐的查询路径。原实验补丁前言所列的 e0d8c3c9 已采用不同实现。此次对照源码后，将前言更正为可无偏移应用的 73d582f，差异内容与原候选一致。11 月 29 日部分图标恢复可辨发生在整套图形组件调整之后，单凭补丁应用成功无法归因。[AdrenoMetal 基线](https://github.com/UniXNU/AdrenoMetal/tree/73d582fd4d5772b1f5fa83581a25077a16f2b6cd) · [许可](../patches/adreno-metal/LICENSE)

UEFI 的 SimpleFb 边界检查来自已有设备适配，上游保留了该补丁的原始提交记录。[设备上游补丁](https://github.com/limingerf/UniXNU-tb710fu/blob/930877449aee3f875202dba06dc56e7a6af4bf17/firmware/patches/0001-simplefb-validate-region-and-propagate-gop-errors.patch)

以下命令分别在两个固定版本的干净源码目录上检查补丁。将示例中的目录变量替换为本地检出位置，检查不会写入设备。

```sh
repo=$PWD
git -C "$ARMCPU_SRC" apply --check "$repo/patches/armcpu/0001-dispatch-gicv3-lpis.patch"
git -C "$ADRENO_SRC" apply --check -p3 "$repo/patches/adreno-metal/0002-use-runtime-iosurface-row-alignment.patch"
```

各组件的许可与版权声明见同目录的许可文件和源码头。

## 设备仓增量补丁

以下补丁以公开设备仓提交 `930877449aee3f875202dba06dc56e7a6af4bf17` 为基线。三份补丁均在该提交的干净源码副本上完成 `git apply --check --whitespace=error-all`。[设备仓基线](https://github.com/limingerf/UniXNU-tb710fu/tree/930877449aee3f875202dba06dc56e7a6af4bf17) · [许可](../patches/DEVICE-PATCHES.LICENSE)

| 补丁 | 变更与验证 |
| --- | --- |
| [触控 SPI 与坐标报告](../patches/touch-input/0001-touch-spi-and-point-reports.patch) | 更新轮询 FIFO 传输、SPI 读缓冲和触点解析，并修正多个启动参数相邻时的字段解析。将补丁应用到基线后，原输入子系统的主机测试通过 338 项检查，包含坐标边界、重复触点和恢复帧。 |
| [USB-C 连接状态](../patches/usb-c/0001-export-ucsi-connector-status.patch) | 通过现有 PMIC GLINK 通道读取连接器状态，并在诊断模式下发布属性。源码集成时将 [UCSI 头文件](../components/ucsi/QcomUcsi.h) 放在 `package/Tb710fuPower/`。协议模拟测试通过，真实外设枚举仍待验。 |
| [背光 I²C 诊断](../patches/backlight/0001-log-geni-i2c-state.patch) | 在探测阶段记录 FIFO、时序及时钟配置。已检查补丁适用性，背光熄灭和唤醒仍待实机复验。 |

补丁的 SHA-256 可在仓库根目录运行 `shasum -a 256 -c patches/SHA256SUMS` 核对。[校验清单](../patches/SHA256SUMS)

## 镜像记录

本次发布可下载补丁和源码。现有诊断镜像含设备专用配置和启动材料，安装及根卷镜像含 Apple IPSW 系统组件。独立 UEFI 调试固件也在原始固件卷中保留了本机路径，并包含来源尚待核实的预编译模块。这些候选已在本地保存并校验。[补丁发布页](https://github.com/fakerUZI/tb710fu-macos/releases/tag/patches-20261201)
