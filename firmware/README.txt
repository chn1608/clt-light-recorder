LightRecorder 实验版固件（AC6 -Oz 构建）
=========================================

版本：V1.1.0-exp

新增：
  - 中文 / English / 日本語 三语言，菜单 → 语言切换；
  - 记录页/历史页散点图，T1/T2 虚线阈值，OK 切换文字/图像；
  - 自动校准：遮住 10 秒平均 + 手电 10 秒平均；
  - USART1 数据点输出：P,秒,光照ADC,T1,T2，PC 工具绘图并线性拟合；
  - USART2 + ATK-BLE02：Android App 遥控、状态回传和同样的 P 点绘图。

保留：
  - 光敏 AO 反相修正：遮住 = 弱光，手电 = 强光；
  - 时间快照：无 VBAT 时上电恢复最后一次设置时间；
  - 阈值、记录、定时、告警断电保存。

文件：
  LightRecorder.hex  —— 推荐，Keil / STM32CubeProgrammer 直接烧录
  LightRecorder.bin  —— 从 0x08000000 开始烧录

烧录：
  1. ST-Link 接 Blue Pill：3.3V / GND / SWDIO(PA13) / SWCLK(PA14)
  2. BOOT0 = 0
  3. STM32CubeProgrammer 选择 ST-Link，打开 LightRecorder.hex，Download
     或在 Keil 中 F8 下载 MDK-ARM/LightRecorder.uvprojx（ARM Compiler 6）

注意：
  - 本 hex 由 MDK-ARM/LightRecorder.uvprojx + ARM Compiler 6.7 + -Oz 生成。
  - 代码约 54KB（含 160 字形三语字库、BLE/PC 点传输），保留 0x0800F000~0x0800FFFF
    作为设置/记录存储页；不要用“全片擦除”验证断电记忆。
  - 基础版 20B 记录会自动迁移为“无散点”的新记录，最多保留最新 10 条。
