# 基于 STM32U5 的低功耗 NFC 健康手环

本工程面向 **NUCLEO-U5A5ZJ-Q（STM32U5A5ZJTxQ）**，使用 LVGL 和 GC9A01 圆屏显示计步、心率和环境温湿度，并通过 ST25DV64KC NFC 标签分享数据。固件支持熄屏低功耗和运动唤醒。心率和血氧估算用于项目演示。

## 编译与烧录

1. 安装 STM32CubeIDE。工程使用 STM32CubeIDE 2.1.1 随附的 GNU Tools for STM32 14.3.rel1 构建。
2. 克隆仓库或下载并解压 ZIP。在 STM32CubeIDE 中选择 **File → Import → General → Existing Projects into Workspace**，将 **Select root directory** 指向仓库的 `STM32CubeIDE` 目录。
3. 勾选 `STM32U5_HealthBand`，保持 **Copy projects into workspace** 未勾选，然后点击 **Finish**。工程通过相对路径读取同一仓库里的驱动和源码。
4. 选择 **Project → Build Project**。默认 Debug 配置在 `STM32CubeIDE/Debug/` 生成 `STM32U5_HealthBand.elf`。
5. 通过板载 ST-LINK 连接开发板，使用 **Run → Debug As → STM32 C/C++ Application** 烧录。串口日志使用 USART1，参数为 `115200 8N1`（`PA9` 为 TX，`PA10` 为 RX）。

仓库中的 `Drivers/` 已包含本工程需要的 STM32CubeU5 V1.8.0 HAL、BSP 和 CMSIS 文件。正常构建可直接使用仓库中的源码和工程配置。根目录的 `STM32U5_HealthBand.ioc` 可用于查看 CubeMX 配置。重新生成代码可能覆盖工程配置和手工维护的外设代码。

## 硬件接线

以下均为 MCU 引脚名。外设与开发板共地，并按模块规格供电。

| 模块 | 信号与 MCU 引脚 |
| --- | --- |
| LSM6DSO 运动传感器 | `I2C1` 的 SCL 接 `PB8`，SDA 接 `PB9`，INT1 接 `PA1` |
| ST25DV64KC NFC 标签 | `I2C1` 的 SCL 接 `PB8`，SDA 接 `PB9` |
| MAX30105 光学传感器 | `I2C2` 的 SCL 接 `PF1`，SDA 接 `PF0`，INT 接 `PC2` |
| DHT11 温湿度传感器 | DATA 接 `PA0` |
| GC9A01 圆屏 | `SPI1` 的 SCK 接 `PA5`，MOSI 接 `PA7`。CS 接 `PA4`，DC 接 `PA6`，RES 接 `PA8`，BLK 接 `PB0` |
| 蜂鸣器控制 | PWM 接 `PA3` |

## NFC 读取

将支持 NFC 的手机靠近标签，用能读取 NDEF 文本记录的应用查看数据。需要手机打开网页时，可在与手机同一局域网的电脑上运行 `python -m http.server 54321 -d web`，再把 `Src/main.c` 中的 `HEALTH_RECORD_WEB_URL` 设置为手机可访问的 `http://<电脑局域网地址>:54321/health_record.html`，重新编译烧录。

## 源码位置

- `Src/`、`Inc/` 包含固件入口、中断和板级配置。
- `STM32CubeIDE/Application/` 包含启动代码、应用、外设模块和界面资源。
- `Drivers/` 和 `Middlewares/lvgl-9.2.2/` 包含编译所需的第三方源码与许可文件。
- `web/health_record.html` 是 NFC 网页模式使用的静态页面。
