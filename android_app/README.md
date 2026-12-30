# LightRecorder Remote（Android 15）

ATK-BLE02 蓝牙遥控器，Android 15（targetSdk 35）原生 Java 应用。  
构建输出位于 build/LightRecorderRemote.apk，使用本机生成的临时调试签名密钥。

## 交互方式

**不使用遥控器按键/按键序列**。所有功能都是 Android 原生控件，App 直接发语义命令给 MCU：

| App 控件 | MCU 动作 |
|---|---|
| 阈值 T1/T2 两个滑块 + “应用阈值” | 直接设置并保存阈值 |
| “设置日期/时间” → Android 日期/时间选择器 | 直接设置 RTC |
| 定时开关 + 开启/关闭时间选择器 | 直接设置每日定时 |
| “开始记录 / 停止并保存” | 直接启停记录 |
| 强光告警开关 | 直接开关告警 |
| “开始自动校准” | 启动 10 秒弱光平均；完成后 App 提示，再点“开始强光平均” |
| “刷新历史” | 读取 10 条记录 |
| “清除全部记录” | 弹确认框后清除 |
| 语言下拉 | App 三语 + 下发 MCU 语言 |

## 功能

- 扫描/连接 **ATK-BLE02**（BLE 从设备透传）；
- 实时显示光照、等级、T1/T2、记录时长、三档时长、时间、定时/告警；
- 记录时接收 `P` 数据点，绘制散点 + T1/T2 虚线 + 线性拟合；
- 保存图像：`Pictures/LightRecorder/LightRecorder_yyyyMMdd_HHmmss.png`；
  文件名和 `DATE_TAKEN` 均使用 **Android 系统时间**；
- 中文 / English / 日本語 三语切换；
- 历史记录列表（日期 + 三档时长）。

## 安装

1. 把 `LightRecorderRemote.apk` 传到手机；
2. 允许“安装未知应用”，安装；
3. Android 15 首次打开会请求 **附近的设备（蓝牙扫描/连接）** 权限，必须允许；
4. 给 ATK-BLE02 上电，确认默认名称 `ATK-BLE02`、115200、透传模式；
5. 打开 App → “连接 BLE”；
6. 连接成功后即可用卡片/开关/滑块操作。

> **必须与新版 MCU 固件配套**：旧固件只支持 K/J/M 和 23 字段状态，新 App 使用语义命令和 30 字段状态；只换 App 会出现“连上但无数据/命令无效”。

## 单片机端协议

USART2（PA2=TX，PA3=RX），115200 8N1，ATK-BLE02 透传。

手机 → MCU：

```text
T,<t1>,<t2>
TM,<year>,<month>,<day>,<hour>,<minute>,<second>
S,<en>,<onh>,<onm>,<ons>,<offh>,<offm>,<offs>
A,<0/1>
R,<0/1>
C
CAL,<1/2/0>
H
L,<0/1/2>
Q
```

所有命令由 App 自动追加 `\r\n`；固件也支持 50ms 无换行兼容解析。

MCU → 手机：

```text
STATE,<screen>,<menu>,<t1>,<t2>,<light>,<level>,<rec>,<elapsed>,
      <d0>,<d1>,<d2>,<sched>,<alarm>,<lang>,<timevalid>,
      <month>,<day>,<hour>,<minute>,<second>,<hist>,<count>,<pot>,
      <onh>,<onm>,<ons>,<offh>,<offm>,<offs>,<calphase>
BEGIN,<T1>,<T2>
P,<秒>,<光照ADC>,<T1>,<T2>
END,<点数>,<总秒数>
HIST,<index>,<mo>,<dd>,<hh>,<mi>,<ss>,<d0>,<d1>,<d2>,<samples>,<t1>,<t2>
HIST_END,<count>
```

- `STATE` 每 500ms 一次；
- `P` 与 PC 工具同一套点协议；
- `HIST` 仅在点“刷新历史”时发送；
- 开机日志 `[LightRecorder] ...` 自动忽略。

## 构建

环境：JDK 17、Android SDK Platform 35、Build-Tools 35.0.0。先设置 JAVA_HOME 和 ANDROID_SDK_ROOT。

```powershell
# 默认输出 android_app\build
.\build_apk.ps1

# 如果 aapt2 报“数据无效”，换一个可写的短路径
.\build_apk.ps1 -BuildDir C:\LRBuild
```

脚本不需要 Gradle/Android Studio；产物 `LightRecorderRemote.apk`。

## 文件

- `MainActivity.java`：原生卡片/开关/滑块/日期时间选择器、BLE、协议、存图；
- `GraphView.java`：散点/阈值/拟合/导出位图；
- `Lang.java`：三语文本；
- `AndroidManifest.xml`、`res/values/strings.xml`；
- `build_apk.ps1`：手工构建脚本。

## 注意

- ATK-BLE02 默认从设备透传；如果被 AT 工具改过模式，先发 `AT+ENTM`。
- 模块逻辑电平 3.3V；VCC 可 3.3~5V，本项目用 3.3V；GND 必须共地。
- 调试构建使用本机生成的临时签名密钥。发布 APK 前请使用自己的发布签名密钥。
- 手机与模块距离建议 <10m。
