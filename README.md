# 联想 TB710FU 的 macOS 27.3 适配记录

2026 年 11 月 28 日，小新 Pad Pro GT（TB710FU）从内置 UFS 启动 macOS 27.3（26C5035r）。现场照片中可以辨认菜单栏、Dock 和桌面图标。后续候选出现过启动重试、黑色背景和 Dock 不可见。11 月 30 日最后一次现场反馈确认已显示锁屏或桌面，壁纸和 Dock 是否恢复仍待同一轮实屏复验。

| 资料 | 内容 |
| --- | --- |
| [实机时间线](docs/PROGRESS.md) | 11 月 28–30 日的构建、桌面照片、串口回读和回归记录 |
| [硬件验收表](docs/HARDWARE.md) | 启动、显示、触控、供电、Wi-Fi、蓝牙、USB、音频、相机和旋转的实测边界 |
| [源码、补丁和上游版本](docs/SOURCES.md) | RAW10 转 Core Media、USB-C 连接状态、蓝牙串口、Wi-Fi 重连、GICv3 中断和图形行对齐实验 |
| [下一轮交接](docs/HANDOFF.md) | 复测次序、记录格式和可复制的协作提示词 |

[下载 12 月 1 日的补丁版](https://github.com/fakerUZI/tb710fu-macos/releases/tag/patches-20261201)，三份新增补丁覆盖触控输入、USB-C 状态和背光诊断。

## 在 Mac 上复核

安装 Xcode Command Line Tools 后，在仓库根目录运行以下命令。

```sh
make test
```

测试使用合成图像、模拟连接消息和中断编号，可在开发机离线运行。Linux 主机安装 C/C++ 编译器和 Make 后可运行 `make test-portable`。Core Media 和 Core Video 测试需要 macOS。编译输出位于 `.build/`。

本仓库保存进度、经过审阅的源码、补丁和主机测试。系统镜像、IPSW、设备备份、签名材料、真实摄像头画面和原始现场日志均由维护者另行保管。上述测试只覆盖各自的组件；整机启动与实际外设的验收见[硬件记录](docs/HARDWARE.md)。
