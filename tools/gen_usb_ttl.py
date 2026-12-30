# -*- coding: utf-8 -*-
"""生成 USB-TTL 串口接线图（与主接线图分开，避免线束重叠）。"""
import os
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "docs", "wiring_usb_ttl.png")

W, H = 1800, 1100
CN = r"C:\Windows\Fonts\simhei.ttf"
MONO = r"C:\Windows\Fonts\consola.ttf"

F_T = ImageFont.truetype(CN, 34)
F_S = ImageFont.truetype(CN, 21)
F_B = ImageFont.truetype(CN, 20)
F_P = ImageFont.truetype(MONO, 19)
F_SM = ImageFont.truetype(CN, 17)

img = Image.new("RGB", (W, H), "#F7F2E7")
d = ImageDraw.Draw(img)
boxes = []

def text(xy, s, font, fill="#1B2631", anchor="la"):
    d.text(xy, s, font=font, fill=fill, anchor=anchor)
    b = d.textbbox(xy, s, font=font, anchor=anchor)
    boxes.append((s, b))

def box(x0, y0, x1, y1, fill, outline, title, sub=""):
    d.rounded_rectangle([x0, y0, x1, y1], radius=18, fill=fill, outline=outline, width=3)
    text(((x0 + x1) // 2, y0 + 18), title, F_B, "#FFFFFF", "ma")
    if sub:
        text(((x0 + x1) // 2, y0 + 48), sub, F_SM, "#EAF2F8", "ma")

def wire(points, color, width=6, dash=False):
    if not dash:
        d.line(points, fill=color, width=width, joint="curve")
        return
    for i in range(len(points) - 1):
        x0, y0 = points[i]
        x1, y1 = points[i + 1]
        dx, dy = x1 - x0, y1 - y0
        n = max(1, int(max(abs(dx), abs(dy)) / 14))
        for k in range(n):
            if k % 2:
                continue
            ax = x0 + dx * k / n
            ay = y0 + dy * k / n
            bx = x0 + dx * (k + 1) / n
            by = y0 + dy * (k + 1) / n
            d.line([(ax, ay), (bx, by)], fill=color, width=width)

def dot(x, y, color, r=6):
    d.ellipse([x - r, y - r, x + r, y + r], fill=color)

# 标题
text((50, 37), "智能光照记录仪 · USB-TTL 串口接线", F_T, "#12334F")
text((52, 88), "只增加 3 根线：GND、PA9→RXD、PA10→TXD（TXD 可选）；VCC 不接，避免双电源。", F_S, "#5D6D7E")
text((70, 150), "Blue Pill 由 ST-Link 供电，3V3 不接 USB-TTL VCC", F_SM, "#5D6D7E")

# Blue Pill
box(100, 200, 560, 850, "#1F618D", "#154360", "STM32F103C8T6 Blue Pill", "只画 USART1 相关引脚")
pins = [
    (330, "GND", "#17202A"),
    (460, "PA9  / USART1_TX", "#1E8449"),
    (530, "PA10 / USART1_RX", "#B9770E"),
]
for y, name, color in pins:
    d.line([(560, y), (625, y)], fill=color, width=6)
    dot(560, y, color)
    text((548, y - 12), name, F_P, "#FFFFFF", "ra")

# USB-TTL
box(1250, 230, 1660, 700, "#6C3483", "#4A235A", "USB-TTL（CH340 / CP2102）", "逻辑电平选 3.3V")
ttl = [
    (290, "VCC", "#E74C3C"),
    (380, "GND", "#17202A"),
    (470, "RXD", "#1E8449"),
    (560, "TXD", "#B9770E"),
]
for y, name, color in ttl:
    d.line([(1195, y), (1250, y)], fill=color, width=6)
    dot(1250, y, color)
    text((1262, y - 12), name, F_P, "#FFFFFF", "la")

# USB 插头
d.rounded_rectangle([1660, 385, 1748, 485], radius=8, fill="#D5D8DC", outline="#566573", width=3)
text((1704, 500), "USB → PC", F_SM, "#34495E", "ma")

# GND
wire([(625, 330), (760, 330), (760, 380), (1195, 380)], "#17202A", 7)
dot(760, 330, "#17202A")
dot(760, 380, "#17202A")

# PA9 -> RXD
wire([(625, 460), (900, 460), (900, 470), (1195, 470)], "#1E8449", 7)
dot(900, 460, "#1E8449")
dot(900, 470, "#1E8449")

# PA10 -> TXD (optional)
wire([(625, 530), (1050, 530), (1050, 560), (1195, 560)], "#B9770E", 7, dash=True)

# VCC not connected
wire([(1195, 290), (1080, 290)], "#E74C3C", 6, dash=True)
d.line([(1060, 270), (1100, 310)], fill="#E74C3C", width=7)
d.line([(1100, 270), (1060, 310)], fill="#E74C3C", width=7)
text((1040, 250), "VCC 不接", F_B, "#C0392B", "ra")

# 线标签
text((690, 300), "GND", F_SM, "#17202A")
text((690, 420), "PA9 → RXD", F_SM, "#1E8449")
text((690, 545), "PA10 ← TXD（可选）", F_SM, "#B9770E")

# 表格
tx0, ty0 = 100, 880
cols = [tx0, tx0 + 260, tx0 + 620, tx0 + 1080]
rows = [
    ("USB-TTL", "Blue Pill", "方向 / 说明"),
    ("GND", "GND", "必须共地"),
    ("RXD", "PA9", "MCU TX → PC RX"),
    ("TXD", "PA10", "PC TX → MCU RX（可选）"),
    ("VCC", "不接", "板子已由 ST-Link 供电，避免双电源"),
]
row_h = 36
d.rectangle([tx0, ty0, tx0 + 1080, ty0 + row_h * len(rows)], fill="#FFFFFF", outline="#BFC9CA", width=2)
for i, row in enumerate(rows):
    y = ty0 + i * row_h
    d.line([(tx0, y), (tx0 + 1080, y)], fill="#D5D8DC", width=1)
    for j, val in enumerate(row):
        text((cols[j] + 12, y + 8), val, F_SM, "#1B2631")
for x in cols[1:]:
    d.line([(x, ty0), (x, ty0 + row_h * len(rows))], fill="#D5D8DC", width=1)

# 说明
text((100, 1060), "115200 8N1，无流控；USB-TTL 逻辑电平选 3.3V；RXD/TXD 交叉连接；GND 必须共地。", F_SM, "#5D6D7E")

# 文字重叠检查（只提示，不影响生成）
bad = []
for i in range(len(boxes)):
    for j in range(i + 1, len(boxes)):
        a, b = boxes[i][1], boxes[j][1]
        if a[2] > b[0] and b[2] > a[0] and a[3] > b[1] and b[3] > a[1]:
            bad.append((boxes[i][0], boxes[j][0]))
print("texts", len(boxes), "overlaps", len(bad))
img.save(OUT)
print("saved", OUT)
