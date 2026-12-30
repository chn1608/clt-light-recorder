# 智能光照记录仪

基于 STM32F103C8T6 的光照测量、记录与远程查看工程。工程包含完整固件源码、Keil 与 STM32CubeIDE 工程、可烧录固件、电脑串口绘图页、Android 蓝牙遥控器源码和硬件接线图。

## 工程组成

| 路径 | 内容 |
| --- | --- |
| Core/Inc、Core/Src | 应用代码、硬件驱动、配置和 OLED 字库 |
| Drivers | STM32F1 HAL 与 CMSIS 基础头文件 |
| Middlewares | FreeRTOS 与 CMSIS-RTOS v2 |
| MDK-ARM | Keil AC6 工程及启动文件 |
| STM32CubeIDE | CubeIDE 工程文件与链接脚本 |
| firmware | 可直接烧录的 .hex 和 .bin 文件 |
| docs | 设备、USB-TTL、蓝牙接线图和架构图 |
| pc_tool | 浏览器串口绘图工具和启动脚本 |
| android_app | Android 原生 Java 应用及构建脚本 |
| tools | OLED 字库和工程图生成脚本 |

## 硬件连接

目标芯片为 STM32F103C8T6。外设使用 3.3 V 逻辑，按键按下接地。

| 外设 | STM32 引脚 | 说明 |
| --- | --- | --- |
| 光敏模拟输出 AO | PA0 | ADC1 光照输入 |
| 10 kΩ 电位器中间端 | PA1 | ADC1 阈值调节输入 |
| ATK-BLE02 TXD / RXD | PA3 / PA2 | USART2，115200 8N1 |
| USB-TTL RXD | PA9 | USART1 单向发送，115200 8N1 |
| USB-TTL GND | GND | 与设备共地，适配器 VCC 不接 |
| UP / OK / DOWN / BACK / REC | PB1 / PB10 / PB11 / PB12 / PB13 | 另一端接 GND，使用 MCU 内部上拉 |
| 蜂鸣器 I/O | PB14 | 低电平触发 |
| OLED SCL / SDA | PB8 / PB9 | 软件 I2C |

完整接线参考 docs/wiring_actual.png、docs/wiring_usb_ttl.png 和 docs/wiring_ble.png。SWD 烧录使用 PA13/SWDIO、PA14/SWCLK 和 GND。Flash 的最后四页由设备用于历史记录和设置，烧录时保留数据区。

## 固件功能

- 每 50 ms 读取光敏输入和电位器。光敏 AO 数值先反向换算，再经过滤波，避免光照档位在分界处反复跳动。
- 通过 T1、T2 分出弱光、中光和强光。默认值为 800 和 2500，均为 12 位 ADC 刻度。
- 阈值可用按键和电位器调节，也可分别对弱光和强光采样 10 秒平均值进行自动校准。校准会在两侧留出余量。
- 记录期间按秒累计三档时长，并保存最多 32 个光照采样点及当时阈值。最多保留 10 条历史。采样点达到上限后逐级平均压缩，并降低采样频率。
- 可设置每日开始和停止时间，支持跨午夜时间段。计划记录使用 RTC 时间。
- OLED 提供中文、英文和日文界面。记录和历史页面可在三档时长与光照趋势图之间切换。
- 强光告警可独立开关。记录和空闲时，只要处于强光档就会定时响铃。
- 设置和历史保存到 STM32 内部 Flash 双副本，并带 CRC 校验和序号。固件也支持从旧记录格式迁移历史。
- ATK-BLE02 可回传实时状态、历史摘要和记录采样点，并接收手机控制命令。

## 运行架构

光敏 / 电位器 → ADC1 → 传感器任务 → 共享数据 → 记录任务

记录任务同时向 OLED 界面、Flash 历史和设置、电脑串口绘图页及 Android 应用提供数据。电脑链路使用 USART1 和 USB-TTL，手机链路使用 USART2 和 ATK-BLE02。

app_system.c 创建采样、按键、界面、记录、蓝牙和存储任务。各个 app_*.c 实现产品逻辑，bsp_*.c 操作外设，app_data.c 提供带互斥锁的共享数据接口。主要采样周期在 Core/Inc/app_config.h 中配置。

## PC 串口协议

记录开始时固件发送阈值，采样期间逐点发送，结束时发送记录摘要。文本编码为 ASCII，每行以 CRLF 结束。

- BEGIN,<T1>,<T2>
- P,<记录秒数>,<光照ADC>,<T1>,<T2>
- END,<点数>,<总秒数>

在 Chrome 或 Edge 打开 pc_tool/serial_plot.html，使用 pc_tool/start_server.bat 启动本地静态服务器，然后选择 USB-TTL 串口连接。网页显示散点、阈值和线性拟合，并可导出 CSV。

## Android BLE 协议

App 通过 BLE GATT 透传文本行，USART2 默认 115200 8N1。固件每 500 ms 推送一次 STATE。主要手机命令如下：

| 命令 | 操作 |
| --- | --- |
| T,<T1>,<T2> | 设置阈值 |
| TM,<年>,<月>,<日>,<时>,<分>,<秒> | 设置设备时钟 |
| S,<开关>,<开时>,<关时> | 设置定时记录 |
| A,<0或1> | 关闭或打开强光告警 |
| R,<0或1> | 停止或启动记录 |
| CAL,<阶段> | 控制两阶段自动校准 |
| H | 请求历史摘要 |
| L,<语言编号> | 设置语言 |
| Q | 请求当前状态 |

MainActivity.java 管理 BLE 连接、控件和命令队列。GraphView.java 绘制实时曲线、阈值和线性拟合，可将图表存入手机相册。Android 子目录中的 README 记录完整数据字段和构建步骤。

## 编译与烧录

### Keil MDK-ARM

打开 MDK-ARM/LightRecorder.uvprojx，选择 ARM Compiler 6 和 ST-Link。工程使用 -Oz 以适应芯片 Flash 容量。编译并烧录时保留最后四页 Flash 数据区。

### STM32CubeIDE

导入 STM32CubeIDE 工程，保持其指向工程根目录下 Core、Drivers、Middlewares 的相对链接，使用 Release 配置编译。

### 预编译固件

firmware/LightRecorder.hex 可由 Keil 或 STM32CubeProgrammer 下载。firmware/LightRecorder.bin 从芯片地址 0x08000000 开始烧录。优先使用 SWD 下载。烧录前确认擦除操作不会覆盖设置和历史所在的末尾四页。

### Android

需要 JDK 17、Android SDK Platform 35 和 Build-Tools 35.0.0。设置 JAVA_HOME 与 ANDROID_SDK_ROOT 后，在 android_app 目录运行 build_apk.ps1。APK 和临时调试签名密钥写入 android_app/build。构建脚本不会把签名密钥或 APK 放进源文件目录。

## 时间保持说明

RTC 在有 VBAT 供电时可保持走时。若没有 VBAT，设备会使用 Flash 中最后一次手动设置的时间快照恢复时钟，停电期间的时间不会自动补算。

## 第三方组件

STM32 HAL、CMSIS 和 FreeRTOS 的原始许可文件保留在各自源码目录。工程未附带本地 Keil 授权文件、Android 签名密钥或预编译 APK。
