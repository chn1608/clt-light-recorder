# -*- coding: utf-8 -*-
"""生成系统框图：应用层 / FreeRTOS 任务 / BSP 驱动 / 硬件。"""
import math
import os
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "docs")
os.makedirs(OUT, exist_ok=True)
W, H = 2200, 1300
CN = r"C:\Windows\Fonts\simhei.ttf"
MONO = r"C:\Windows\Fonts\consola.ttf"
F_T = ImageFont.truetype(CN, 44)
F_S = ImageFont.truetype(CN, 21)
F_L = ImageFont.truetype(CN, 24)
F_B = ImageFont.truetype(CN, 20)
F_SM = ImageFont.truetype(CN, 17)
F_M = ImageFont.truetype(MONO, 17)
F_HEAD = ImageFont.truetype(CN, 19)

img = Image.new("RGB", (W, H), "#FFFFFF")
d = ImageDraw.Draw(img)
boxes = []


def tx(x, y, s, font, fill="#1B1B1B", anchor="la", bg=None):
    bb = d.textbbox((x, y), s, font=font, anchor=anchor)
    if bg:
        d.rectangle([bb[0] - 2, bb[1] - 1, bb[2] + 2, bb[3] + 1], fill=bg)
    d.text((x, y), s, font=font, fill=fill, anchor=anchor)
    boxes.append((bb, s))
    return bb


def box(x1, y1, x2, y2, fill, edge, title, sub1="", sub2="", tcol="#FFFFFF", scol="#ECF0F1", r=12):
    d.rounded_rectangle([x1, y1, x2, y2], radius=r, fill=fill, outline=edge, width=2)
    cx = (x1 + x2) // 2
    tx(cx, y1 + 14, title, F_B, tcol, anchor="ma", bg=fill)
    if sub1:
        tx(cx, y1 + 46, sub1, F_SM, scol, anchor="ma", bg=fill)
    if sub2:
        tx(cx, y1 + 70, sub2, F_SM, scol, anchor="ma", bg=fill)


def arrow(x1, y1, x2, y2, color="#566573", width=3):
    d.line([(x1, y1), (x2, y2)], fill=color, width=width)
    ang = math.atan2(y2 - y1, x2 - x1)
    L = 14
    for s in (0.5, -0.5):
        d.line([(x2, y2), (x2 - L * math.cos(ang - s), y2 - L * math.sin(ang - s))],
               fill=color, width=width)


tx(50, 30, "智能光照记录仪 · 系统框图", F_T, "#12334F")
tx(52, 96, "STM32F103C8T6 | HAL 库 | FreeRTOS（CMSIS-RTOS v2）| 5 任务 + BLE 透传 + 数据中心 + 掉电存储", F_S, "#555555")

for y1, y2, label, col in [
    (130, 310, "应用层", "#EAF2F8"),
    (360, 580, "FreeRTOS 任务", "#E8F8F5"),
    (620, 840, "BSP / 驱动层", "#FEF9E7"),
    (880, 1080, "硬件层", "#F5EEF8"),
]:
    d.rounded_rectangle([50, y1, 1500, y2], radius=16, fill=col, outline="#D5D8DC", width=2)
    tx(66, y1 + 10, label, F_L, "#12334F", bg=col)

# 应用层
box(110, 180, 480, 288, "#2874A6", "#1B4F72", "UI 状态机", "菜单 / 阈值 / 时间 / 定时", "记录 / 历史 / 语言 / 校准")
box(520, 180, 890, 288, "#1E8449", "#145A32", "记录引擎", "秒级累计 / 32 点散点", "定时启停 / 强光告警")
box(930, 180, 1400, 288, "#7D3C98", "#5B2C6F", "数据中心", "互斥锁保护共享状态", "设置 / 记录 / 传感器快照")

# 任务层
tasks = [
    ("KeyTask", "按键扫描", "优先级 10 / 10ms", "#5D6D7E"),
    ("SensorTask", "ADC 采样", "优先级 9 / 50ms", "#148F77"),
    ("UITask", "OLED 刷新", "优先级 8 / 100ms", "#2874A6"),
    ("RecordTask", "记录 / 定时", "优先级 5 / 100ms", "#B9770E"),
    ("StorageTask", "Flash 存储", "优先级 1 / 事件", "#7D3C98"),
]
x = 70
for name, sub, meta, col in tasks:
    box(x, 405, x + 270, 545, col, "#1B2631", name, sub, meta)
    x += 286

# 驱动层
drivers = [
    ("OLED", "软件 I2C", "PB8 / PB9", "#2C3E50"),
    ("ADC1", "PA0 / PA1", "12 位 + 滤波", "#1E6F5C"),
    ("RTC", "LSE / LSI", "月日时分秒", "#6C3483"),
    ("Flash", "最后 4 页", "双 bank 掉电保护", "#922B21"),
    ("Keys", "5 个按键", "上拉 + 去抖", "#34495E"),
    ("Buzzer", "PB14", "低电平触发", "#B03A2E"),
]
x = 70
for name, sub, meta, col in drivers:
    box(x, 665, x + 225, 790, col, "#1B2631", name, sub, meta)
    x += 240

# 硬件层
hw = [
    ("0.96\" OLED", "128x64 I2C"),
    ("光敏模块", "AO 模拟量"),
    ("电位器", "阈值调节"),
    ("按键 x5", "UP/DOWN/OK/BACK/REC"),
    ("蜂鸣器", "告警/提示"),
    ("32.768k", "RTC 晶振"),
]
x = 70
for name, sub in hw:
    box(x, 920, x + 225, 1035, "#5B2C6F", "#3A1C4A", name, sub, "")
    x += 240

# 层间箭头
for x in (295, 705, 1165):
    arrow(x, 288, x, 400)
for x in (205, 445, 685, 925, 1165):
    arrow(x, 545, x, 660)
for x in (180, 420, 660, 900, 1140, 1380):
    arrow(x, 790, x, 915)

# 右侧任务表
PX1, PX2 = 1540, 2150
d.rounded_rectangle([PX1, 130, PX2, 1080], radius=16, fill="#FFFFFF", outline="#BFC9CA", width=2)
tx((PX1 + PX2) // 2, 148, "任务配置", F_L, "#12334F", anchor="ma")
cols = [PX1 + 18, PX1 + 150, PX1 + 250, PX1 + 360]
heads = ["任务", "优先级", "栈(字)", "周期"]
for c, h in zip(cols, heads):
    tx(c, 196, h, F_HEAD, "#12334F", bg="#D6EAF8")
d.line([(PX1 + 10, 226), (PX2 - 10, 226)], fill="#BFC9CA", width=2)
rows = [
    ("KeyTask", "10", "96", "10ms"),
    ("SensorTask", "9", "192", "50ms"),
    ("UITask", "8", "512", "100ms"),
    ("RecordTask", "5", "256", "100ms"),
    ("StorageTask", "1", "192", "事件"),
]
y = 240
for i, r in enumerate(rows):
    if i % 2 == 0:
        d.rectangle([PX1 + 10, y - 4, PX2 - 10, y + 28], fill="#F8F9F9")
    for c, v in zip(cols, r):
        tx(c, y, v, F_M if v.isascii() else F_B, "#1B1B1B")
    y += 38

tx(PX1 + 18, 470, "设计要点", F_L, "#922B21")
notes = [
    "- 按键任务最高优先级，保证响应。",
    "- 传感器任务 50ms 采样 + 一阶滤波。",
    "- UI 只在有变化时刷新 OLED 页。",
    "- 记录任务按实际毫秒累计到秒。",
    "- 存储任务独占 Flash 擦写。",
    "- 双 bank + CRC16 掉电保护。",
    "- RTC 优先 LSE，失败自动 LSI。",
    "- ADC 12 位，阈值回差 40。",
]
y = 512
for n in notes:
    tx(PX1 + 18, y, n, F_SM, "#333333")
    y += 38

tx(PX1 + 18, 840, "内存占用（MDK AC6）", F_B, "#12334F")
tx(PX1 + 18, 872, "Code 43.3KB / RO 10.2KB", F_M, "#333333")
tx(PX1 + 18, 898, "RW 0.03KB / ZI 18.6KB", F_M, "#333333")
tx(PX1 + 18, 924, "Flash 预留 60KB，最后 4KB 存储", F_SM, "#333333")


def ov(a, b):
    return not (a[2] <= b[0] + 1 or b[2] <= a[0] + 1 or a[3] <= b[1] + 1 or b[3] <= a[1] + 1)


bad = []
for i in range(len(boxes)):
    for j in range(i + 1, len(boxes)):
        if ov(boxes[i][0], boxes[j][0]):
            bad.append((boxes[i][1], boxes[j][1]))
print("texts", len(boxes), "overlaps", len(bad))
for b in bad[:10]:
    print("  ", b)

img.save(os.path.join(OUT, "system_architecture.png"))
print("saved", os.path.join(OUT, "system_architecture.png"))
