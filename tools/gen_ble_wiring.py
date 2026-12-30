# -*- coding: utf-8 -*-
"""生成 ATK-BLE02 蓝牙模块接线图（USART2）。"""
import os
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "docs", "wiring_ble.png")

W, H = 1800, 1100
CN = r"C:\Windows\Fonts\simhei.ttf"
MONO = r"C:\Windows\Fonts\consola.ttf"
F_T = ImageFont.truetype(CN, 34)
F_S = ImageFont.truetype(CN, 20)
F_B = ImageFont.truetype(CN, 19)
F_SM = ImageFont.truetype(CN, 16)
F_P = ImageFont.truetype(MONO, 18)

img = Image.new("RGB", (W, H), "#F7F2E7")
d = ImageDraw.Draw(img)
boxes = []

def text(xy, s, font, fill="#1B2631", anchor="la"):
    d.text(xy, s, font=font, fill=fill, anchor=anchor)
    boxes.append((s, d.textbbox(xy, s, font=font, anchor=anchor)))

def dot(x, y, color, r=7):
    d.ellipse([x-r, y-r, x+r, y+r], fill=color)

def wire(points, color, width=7):
    d.line(points, fill=color, width=width, joint="curve")

# title
text((50, 34), "智能光照记录仪 · ATK-BLE02 蓝牙接线", F_T, "#12334F")
text((52, 84), "USART2：PA2=TX，PA3=RX；模块默认 115200 8N1、从设备透传。", F_S, "#5D6D7E")
text((70, 132), "蓝牙模块 VCC 用 3.3V；GND 必须共地；TXD/RXD 交叉。", F_SM, "#5D6D7E")

# Blue Pill
d.rounded_rectangle([100, 200, 580, 860], radius=18, fill="#1F618D", outline="#154360", width=3)
text((340, 218), "STM32F103C8T6 Blue Pill", F_B, "#FFFFFF", "ma")
text((340, 248), "只画 USART2 + 电源", F_SM, "#EAF2F8", "ma")
pins = [
    (330, "3V3", "#E74C3C"),
    (420, "GND", "#17202A"),
    (550, "PA2 / USART2_TX", "#1E8449"),
    (640, "PA3 / USART2_RX", "#B9770E"),
]
for y, name, color in pins:
    d.line([(580, y), (650, y)], fill=color, width=7)
    dot(580, y, color)
    text((568, y-12), name, F_P, "#FFFFFF", "ra")

# BLE module
d.rounded_rectangle([1280, 230, 1680, 760], radius=18, fill="#6C3483", outline="#4A235A", width=3)
text((1480, 248), "ATK-BLE02 / MW579", F_B, "#FFFFFF", "ma")
text((1480, 278), "BLE 4.2 从设备透传", F_SM, "#EAF2F8", "ma")
text((1480, 304), "默认名称：ATK-BLE02", F_SM, "#EAF2F8", "ma")
ble = [
    (340, "VCC", "#E74C3C"),
    (430, "GND", "#17202A"),
    (560, "RXD", "#1E8449"),
    (650, "TXD", "#B9770E"),
]
for y, name, color in ble:
    d.line([(1225, y), (1280, y)], fill=color, width=7)
    dot(1280, y, color)
    text((1292, y-12), name, F_P, "#FFFFFF", "la")

# wires
wire([(650, 330), (850, 330), (850, 340), (1225, 340)], "#E74C3C", 7)
wire([(650, 420), (900, 420), (900, 430), (1225, 430)], "#17202A", 7)
wire([(650, 550), (1000, 550), (1000, 560), (1225, 560)], "#1E8449", 7)
wire([(650, 640), (1100, 640), (1100, 650), (1225, 650)], "#B9770E", 7)

text((690, 300), "3.3V → VCC", F_SM, "#C0392B")
text((690, 390), "GND → GND", F_SM, "#17202A")
text((690, 520), "PA2 → RXD", F_SM, "#1E8449")
text((690, 610), "PA3 ← TXD", F_SM, "#B9770E")

# table
tx0, ty0 = 100, 900
row_h = 34
rows = [
    ("ATK-BLE02", "Blue Pill", "说明"),
    ("VCC", "3V3", "模块支持 3.3~5V，这里用 3.3V"),
    ("GND", "GND", "必须共地"),
    ("RXD", "PA2 / USART2_TX", "MCU 发送 → 蓝牙模块接收"),
    ("TXD", "PA3 / USART2_RX", "蓝牙模块发送 → MCU 接收"),
]
d.rectangle([tx0, ty0, tx0+1450, ty0+row_h*len(rows)], fill="#FFFFFF", outline="#BFC9CA", width=2)
for i, row in enumerate(rows):
    y = ty0 + i*row_h
    d.line([(tx0, y), (tx0+1450, y)], fill="#D5D8DC", width=1)
    xs = [tx0+12, tx0+240, tx0+620]
    for x, val in zip(xs, row):
        text((x, y+7), val, F_SM, "#1B2631")
for x in [tx0+240, tx0+620]:
    d.line([(x, ty0), (x, ty0+row_h*len(rows))], fill="#D5D8DC", width=1)

text((100, 1080), "模块默认 115200 8N1，若被配置为 AT 模式，先发 AT+ENTM 进入透传；不同批次丝印顺序可能不同，按功能名接。", F_SM, "#5D6D7E")

bad = []
for i in range(len(boxes)):
    for j in range(i+1, len(boxes)):
        a, b = boxes[i][1], boxes[j][1]
        if a[2] > b[0] and b[2] > a[0] and a[3] > b[1] and b[3] > a[1]:
            bad.append((boxes[i][0], boxes[j][0]))
print("texts", len(boxes), "overlaps", len(bad))
img.save(OUT)
print("saved", OUT)
