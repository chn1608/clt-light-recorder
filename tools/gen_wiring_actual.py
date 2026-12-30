# -*- coding: utf-8 -*-
"""按实物模块重画接线图：
- Blue Pill 仅画已使用引脚，严格按实物左右排针位置；
- 光敏 AO/DO/GND/VCC；蜂鸣器 VCC/I/O/GND；OLED GND/VCC/SCL/SDA；
- 左侧模块走左侧电源轨，右侧模块走右侧电源轨，信号分区走线，减少交叉。
"""
import os
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "docs")
os.makedirs(OUT, exist_ok=True)

W, H = 3000, 1800
CN = r"C:\Windows\Fonts\simhei.ttf"
MONO = r"C:\Windows\Fonts\consola.ttf"
F_T = ImageFont.truetype(CN, 46)
F_S = ImageFont.truetype(CN, 22)
F_SEC = ImageFont.truetype(CN, 28)
F_MOD = ImageFont.truetype(CN, 25)
F_PIN = ImageFont.truetype(MONO, 18)
F_PIN_CN = ImageFont.truetype(CN, 18)
F_TABLE = ImageFont.truetype(CN, 18)
F_HEAD = ImageFont.truetype(CN, 20)
F_NOTE = ImageFont.truetype(CN, 18)
F_KEY = ImageFont.truetype(CN, 23)

BG = "#FFFDF8"
BOARD = "#F5EBD9"
BOARD_EDGE = "#D9C7A7"
MCU = "#1F4E79"
MCU_EDGE = "#12334F"
OLED = "#2C3E50"
LIGHT = "#1E6F5C"
POT = "#6C3483"
BUZZ = "#922B21"
KEY = "#34495E"
RED = "#E74C3C"
BLACK = "#2C3E50"
GREEN = "#27AE60"
ORANGE = "#E67E22"
YELLOW = "#F1C40F"
CYAN = "#17A2B8"
PURPLE = "#8E44AD"
BROWN = "#8B4513"
BLUE = "#2980B9"
PINK = "#E84393"
DGREEN = "#145A32"
RORANGE = "#D35400"
GRAY = "#7F8C8D"
LGRAY = "#BDC3C7"

img = Image.new("RGB", (W, H), BG)
d = ImageDraw.Draw(img)
texts = []


def text(xy, s, font, fill="#1B1B1B", anchor="la", bg=None, pad=2, check=True):
    x, y = xy
    bb = d.textbbox((x, y), s, font=font, anchor=anchor)
    if bg:
        d.rectangle([bb[0] - pad, bb[1] - pad, bb[2] + pad, bb[3] + pad], fill=bg)
    d.text((x, y), s, font=font, fill=fill, anchor=anchor)
    if check:
        texts.append((bb, s))
    return bb


def wire(points, color, width=5):
    for i in range(len(points) - 1):
        d.line([points[i], points[i + 1]], fill=color, width=width)
    for p in points:
        r = width // 2
        d.ellipse([p[0] - r, p[1] - r, p[0] + r, p[1] + r], fill=color)


def dot(x, y, color, r=7):
    d.ellipse([x - r, y - r, x + r, y + r], fill=color, outline="white", width=2)


def box(x1, y1, x2, y2, fill, edge, radius=14, width=3):
    d.rounded_rectangle([x1, y1, x2, y2], radius=radius, fill=fill, outline=edge, width=width)


def stub(x, y, color="#7F8C8D", length=24, up=False):
    y2 = y - length if up else y + length
    d.line([(x, y), (x, y2)], fill=color, width=4)
    d.ellipse([x - 5, y2 - 5, x + 5, y2 + 5], fill="#F5F5F5", outline=color, width=2)
    return y2


# ---------------- 标题 ----------------
text((50, 32), "智能光照记录仪 · 实物模块接线图", F_T, "#12334F")
text((52, 100), "STM32F103C8T6 Blue Pill ｜ 光敏 LM393 ｜ 低电平蜂鸣器 ｜ 0.96\" I2C OLED（实物 4 针 GND/VCC/SCL/SDA）", F_S, "#555555")
text((52, 132), "按模块丝印与 Blue Pill 实际排针侧绘制；左右分区走线，同一线束不重复占用同一段路径。", F_NOTE, "#6B6B6B")

# 面包板底色（装饰）
box(40, 190, 2180, 1500, BOARD, BOARD_EDGE, radius=22, width=4)
for row_y in range(230, 1480, 34):
    for i in range(78):
        hx = 80 + i * 27
        d.ellipse([hx - 2, row_y - 2, hx + 2, row_y + 2], fill="#E4D8C2")

# ---------------- Blue Pill ----------------
BX1, BY1, BX2, BY2 = 1100, 220, 1400, 1120
box(BX1, BY1, BX2, BY2, MCU, MCU_EDGE, radius=26, width=4)
text(((BX1 + BX2) // 2, 178), "STM32F103C8T6 Blue Pill", F_MOD, "#12334F", anchor="ma", check=True)
text(((BX1 + BX2) // 2, 202), "仅画已使用引脚，其余引脚悬空", F_PIN_CN, "#7F8C8D", anchor="ma")
text(((BX1 + BX2) // 2, 246), "72MHz ｜ 3.3V 逻辑", F_PIN_CN, "#D6EAF8", anchor="ma")
text(((BX1 + BX2) // 2, 1060), "SWD: PA13 / PA14", F_PIN_CN, "#D6EAF8", anchor="ma")

# 实际排针侧（仅使用引脚，保持相对顺序）
left_pins = [
    ("3V3", 300, RED),
    ("GND", 370, BLACK),
    ("PB11", 470, BROWN),
    ("PB10", 550, BLUE),
    ("PB1", 630, PURPLE),
    ("PA1", 760, ORANGE),
    ("PA0", 840, GREEN),
]
right_pins = [
    ("3V3", 300, RED),
    ("GND", 370, BLACK),
    ("PB9", 470, CYAN),
    ("PB8", 550, YELLOW),
    ("PB14", 760, RORANGE),
    ("PB13", 900, DGREEN),
    ("PB12", 980, PINK),
]
for name, y, _c in left_pins:
    text((BX1 + 14, y), name, F_PIN, "white", anchor="lm")
    d.line([(BX1, y), (BX1 - 40, y)], fill="#E5E8E8", width=4)
    d.ellipse([BX1 - 45, y - 5, BX1 - 35, y + 5], fill="#F5F5F5", outline="#7F8C8D", width=2)
for name, y, _c in right_pins:
    text((BX2 - 14, y), name, F_PIN, "white", anchor="rm")
    d.line([(BX2, y), (BX2 + 40, y)], fill="#E5E8E8", width=4)
    d.ellipse([BX2 + 35, y - 5, BX2 + 45, y + 5], fill="#F5F5F5", outline="#7F8C8D", width=2)

# ---------------- 电源轨 ----------------
L_VCC_X, L_GND_X = 150, 190
R_GND_X, R_VCC_X = 2060, 2100
d.line([(L_VCC_X, 300), (L_VCC_X, 1460)], fill=RED, width=7)
d.line([(L_GND_X, 370), (L_GND_X, 1460)], fill=BLACK, width=7)
d.line([(R_GND_X, 370), (R_GND_X, 1460)], fill=BLACK, width=7)
d.line([(R_VCC_X, 300), (R_VCC_X, 1460)], fill=RED, width=7)
text((L_VCC_X - 10, 280), "3.3V", F_PIN_CN, RED, anchor="rm", bg=BG)
text((L_GND_X - 10, 350), "GND", F_PIN_CN, BLACK, anchor="rm", bg=BG)
text((R_VCC_X + 10, 280), "3.3V", F_PIN_CN, RED, anchor="lm", bg=BG)
text((R_GND_X + 10, 350), "GND", F_PIN_CN, BLACK, anchor="lm", bg=BG)

# 板子电源到左右电源轨
wire([(BX1 - 40, 300), (L_VCC_X, 300)], RED, 6)
wire([(BX1 - 40, 370), (L_GND_X, 370)], BLACK, 6)
wire([(BX2 + 40, 300), (R_VCC_X, 300)], RED, 6)
wire([(BX2 + 40, 370), (R_GND_X, 370)], BLACK, 6)
for x, y, c in [(L_VCC_X, 300, RED), (L_GND_X, 370, BLACK), (R_VCC_X, 300, RED), (R_GND_X, 370, BLACK)]:
    dot(x, y, c)

# ---------------- 左侧按键（DOWN/OK/UP，按板子引脚顺序排列） ----------------
text((650, 330), "按键按引脚顺序排列，功能以丝印为准", F_PIN_CN, "#555555", bg=BOARD)
keys_left = [
    ("DOWN", "PB11", 360, 470, BROWN),
    ("OK", "PB10", 480, 590, BLUE),
    ("UP", "PB1", 600, 710, PURPLE),
]
for name, pin, y1, y2, col in keys_left:
    box(650, y1, 920, y2, KEY, "#1B2631")
    text((785, y1 + 22), name, F_KEY, "white", anchor="ma")
    text((785, y1 + 52), pin, F_PIN, "#D5D8DC", anchor="ma")
    # 信号脚在右侧，GND 脚在左侧
    sig_y = y1 + 30
    gnd_y = y1 + 60
    d.line([(920, sig_y), (945, sig_y)], fill=col, width=4)
    d.ellipse([940, sig_y - 5, 950, sig_y + 5], fill=col)
    d.line([(650, gnd_y), (625, gnd_y)], fill=BLACK, width=4)
    d.ellipse([620, gnd_y - 5, 630, gnd_y + 5], fill=BLACK)

# 左侧按键信号：板子引脚 -> 各自 x 通道 -> 按键右侧
wire([(BX1 - 40, 470), (980, 470), (980, 390), (945, 390)], BROWN, 5)
wire([(BX1 - 40, 550), (960, 550), (960, 510), (945, 510)], BLUE, 5)
wire([(BX1 - 40, 630), (940, 630), (940, 630), (945, 630)], PURPLE, 5)
# 上面 UP 的 y 是 630，与其按键信号脚 y=630 对齐
# 修正 DOWN/OK 到各自按键信号脚的横段
wire([(980, 390), (945, 390)], BROWN, 5)
wire([(960, 510), (945, 510)], BLUE, 5)

# 左侧按键 GND：左侧短母线，上绕到左 GND 轨
d.line([(625, 420), (625, 670)], fill=BLACK, width=5)
for name, pin, y1, y2, col in keys_left:
    gy = y1 + 60
    d.line([(625, gy), (625, gy)], fill=BLACK, width=5)
    dot(625, gy, BLACK)
wire([(625, 420), (L_GND_X, 420)], BLACK, 5)
dot(L_GND_X, 420, BLACK)

# ---------------- 左侧：电位器 ----------------
POT_X1, POT_Y1, POT_X2, POT_Y2 = 250, 760, 500, 930
box(POT_X1, POT_Y1, POT_X2, POT_Y2, POT, "#4A235A")
text(((POT_X1 + POT_X2) // 2, POT_Y1 + 22), "10kΩ 电位器", F_MOD, "white", anchor="ma")
text(((POT_X1 + POT_X2) // 2, POT_Y1 + 54), "阈值 T1 / T2", F_PIN_CN, "#E8DAEF", anchor="ma")
pot_pins = [("VCC", 310, RED), ("GND", 380, BLACK), ("AO", 450, ORANGE)]
for name, x, _c in pot_pins:
    text((x, POT_Y2 - 20), name, F_PIN, "white", anchor="ma")
    stub(x, POT_Y2, "#D5D8DC", 20)
# 电位器 AO -> PA1
wire([(450, POT_Y2 + 20), (450, 960), (700, 960), (700, 760), (BX1 - 40, 760)], ORANGE, 5)
# 电位器 VCC/GND 到左轨
wire([(310, POT_Y2 + 20), (310, 980), (L_VCC_X, 980)], RED, 5)
wire([(380, POT_Y2 + 20), (380, 1005), (L_GND_X, 1005)], BLACK, 5)
dot(L_VCC_X, 980, RED)
dot(L_GND_X, 1005, BLACK)

# ---------------- 左侧：光敏 ----------------
LIGHT_X1, LIGHT_Y1, LIGHT_X2, LIGHT_Y2 = 250, 1040, 580, 1240
box(LIGHT_X1, LIGHT_Y1, LIGHT_X2, LIGHT_Y2, LIGHT, "#145A32")
text(((LIGHT_X1 + LIGHT_X2) // 2, LIGHT_Y1 + 18), "光敏传感器 LM393", F_MOD, "white", anchor="ma")
text(((LIGHT_X1 + LIGHT_X2) // 2, LIGHT_Y1 + 50), "AO / DO / GND / VCC", F_PIN_CN, "#D5F5E3", anchor="ma")
text(((LIGHT_X1 + LIGHT_X2) // 2, LIGHT_Y1 + 80), "使用 AO 模拟量", F_PIN_CN, "#D5F5E3", anchor="ma")
light_pins = [("AO", 300, GREEN), ("DO", 370, GRAY), ("GND", 440, BLACK), ("VCC", 510, RED)]
for name, x, _c in light_pins:
    text((x, LIGHT_Y2 - 22), name, F_PIN, "white", anchor="ma")
    stub(x, LIGHT_Y2, "#D5D8DC", 20)
# 光敏 AO -> PA0
wire([(300, LIGHT_Y2 + 20), (300, 1290), (680, 1290), (680, 840), (BX1 - 40, 840)], GREEN, 5)
# 光敏 GND/VCC -> 左轨
wire([(440, LIGHT_Y2 + 20), (440, 1310), (L_GND_X, 1310)], BLACK, 5)
wire([(510, LIGHT_Y2 + 20), (510, 1335), (L_VCC_X, 1335)], RED, 5)
dot(L_GND_X, 1310, BLACK)
dot(L_VCC_X, 1335, RED)
# DO 不接
text((370, LIGHT_Y2 + 30), "DO 不接", F_PIN_CN, "#7F8C8D", anchor="ma")

# ---------------- 右侧：OLED ----------------
OLED_X1, OLED_Y1, OLED_X2, OLED_Y2 = 1560, 400, 1980, 680
box(OLED_X1, OLED_Y1, OLED_X2, OLED_Y2, OLED, "#1B2631")
text(((OLED_X1 + OLED_X2) // 2, OLED_Y1 + 22), "0.96\" OLED（I2C）", F_MOD, "white", anchor="ma")
text(((OLED_X1 + OLED_X2) // 2, OLED_Y1 + 54), "实物 4 针：GND VCC SCL SDA", F_PIN_CN, "#D5D8DC", anchor="ma")
text(((OLED_X1 + OLED_X2) // 2, OLED_Y1 + 84), "不是 UART 串口屏", F_PIN_CN, "#F9E79F", anchor="ma")
text(((OLED_X1 + OLED_X2) // 2, OLED_Y1 + 112), "照片倒放，以丝印可读方向为准", F_PIN_CN, "#F9E79F", anchor="ma")
oled_pins = [("GND", 1620, BLACK), ("VCC", 1720, RED), ("SCL", 1820, YELLOW), ("SDA", 1920, CYAN)]
for name, x, _c in oled_pins:
    text((x, OLED_Y2 - 22), name, F_PIN, "white", anchor="ma")
    stub(x, OLED_Y2, "#D5D8DC", 20)
# SCL -> PB8, SDA -> PB9
wire([(1820, OLED_Y2 + 20), (1820, 720), (1500, 720), (1500, 550), (BX2 + 40, 550)], YELLOW, 5)
wire([(1920, OLED_Y2 + 20), (1920, 750), (1520, 750), (1520, 470), (BX2 + 40, 470)], CYAN, 5)
# OLED VCC/GND -> 右轨
wire([(1720, OLED_Y2 + 20), (1720, 780), (R_VCC_X, 780)], RED, 5)
wire([(1620, OLED_Y2 + 20), (1620, 810), (R_GND_X, 810)], BLACK, 5)
dot(R_VCC_X, 780, RED)
dot(R_GND_X, 810, BLACK)

# ---------------- 右侧：蜂鸣器 ----------------
BUZ_X1, BUZ_Y1, BUZ_X2, BUZ_Y2 = 1560, 880, 1880, 1080
box(BUZ_X1, BUZ_Y1, BUZ_X2, BUZ_Y2, BUZZ, "#641E16")
text(((BUZ_X1 + BUZ_X2) // 2, BUZ_Y1 + 20), "蜂鸣器（低电平触发）", F_MOD, "white", anchor="ma")
text(((BUZ_X1 + BUZ_X2) // 2, BUZ_Y1 + 52), "实物 3 针：VCC I/O GND", F_PIN_CN, "#FADBD8", anchor="ma")
buz_pins = [("VCC", 1620, RED), ("I/O", 1720, RORANGE), ("GND", 1820, BLACK)]
for name, x, _c in buz_pins:
    text((x, BUZ_Y2 - 22), name, F_PIN, "white", anchor="ma")
    stub(x, BUZ_Y2, "#D5D8DC", 20)
# I/O -> PB14
wire([(1720, BUZ_Y2 + 20), (1720, 1120), (1540, 1120), (1540, 760), (BX2 + 40, 760)], RORANGE, 5)
# VCC/GND -> 右轨
wire([(1620, BUZ_Y2 + 20), (1620, 1150), (R_VCC_X, 1150)], RED, 5)
wire([(1820, BUZ_Y2 + 20), (1820, 1180), (R_GND_X, 1180)], BLACK, 5)
dot(R_VCC_X, 1150, RED)
dot(R_GND_X, 1180, BLACK)

# ---------------- 右侧按键（REC/BACK） ----------------
keys_right = [
    ("REC", "PB13", 1210, 1320, DGREEN),
    ("BACK", "PB12", 1350, 1460, PINK),
]
for name, pin, y1, y2, col in keys_right:
    box(1560, y1, 1840, y2, KEY, "#1B2631")
    text((1700, y1 + 22), name, F_KEY, "white", anchor="ma")
    text((1700, y1 + 52), pin, F_PIN, "#D5D8DC", anchor="ma")
    sig_y = y1 + 30
    gnd_y = y1 + 60
    d.line([(1560, sig_y), (1535, sig_y)], fill=col, width=4)
    d.ellipse([1530, sig_y - 5, 1540, sig_y + 5], fill=col)
    d.line([(1840, gnd_y), (1865, gnd_y)], fill=BLACK, width=4)
    d.ellipse([1860, gnd_y - 5, 1870, gnd_y + 5], fill=BLACK)

# REC -> PB13, BACK -> PB12
wire([(BX2 + 40, 900), (1460, 900), (1460, 1240), (1535, 1240)], DGREEN, 5)
wire([(BX2 + 40, 980), (1480, 980), (1480, 1380), (1535, 1380)], PINK, 5)

# 右按键 GND 母线
d.line([(1865, 1270), (1865, 1410)], fill=BLACK, width=5)
for name, pin, y1, y2, col in keys_right:
    dot(1865, y1 + 60, BLACK)
wire([(1865, 1410), (1865, 1450), (R_GND_X, 1450)], BLACK, 5)
dot(R_GND_X, 1450, BLACK)

# ---------------- 说明 / 接线表 ----------------
TX1, TX2 = 2250, 2960
box(TX1, 230, TX2, 1410, "#FFFFFF", "#BFC9CA", radius=16, width=3)
text(((TX1 + TX2) // 2, 248), "接线表（按实物引脚）", F_SEC, "#12334F", anchor="ma")

cols = [TX1 + 18, TX1 + 180, TX1 + 520]
heads = ["MCU", "模块引脚", "线色"]
for c, h in zip(cols, heads):
    text((c, 300), h, F_HEAD, "#12334F", bg="#D6EAF8")
d.line([(TX1 + 10, 332), (TX2 - 10, 332)], fill="#BFC9CA", width=2)

rows = [
    ("3V3", "四模块 VCC", "红", RED),
    ("GND", "所有模块 GND", "黑", BLACK),
    ("PA0", "光敏 AO（丝印第 1 脚）", "绿", GREEN),
    ("PA1", "电位器 AO（中间脚）", "橙", ORANGE),
    ("PB8", "OLED SCL（正常方向第 3 脚）", "黄", YELLOW),
    ("PB9", "OLED SDA（正常方向第 4 脚）", "青", CYAN),
    ("PB14", "蜂鸣器 I/O（中间脚）", "红橙", RORANGE),
    ("PB1", "按键 UP", "紫", PURPLE),
    ("PB11", "按键 DOWN", "棕", BROWN),
    ("PB10", "按键 OK", "蓝", BLUE),
    ("PB12", "按键 BACK", "粉", PINK),
    ("PB13", "按键 REC", "深绿", DGREEN),
    ("PA9", "调试 TX（可选）", "灰", GRAY),
    ("PA10", "调试 RX（可选）", "浅灰", LGRAY),
    ("5V", "不接", "—", "#CCCCCC"),
]
y = 350
for i, (mcu, mod, cname, col) in enumerate(rows):
    if i % 2 == 0:
        d.rectangle([TX1 + 10, y - 4, TX2 - 10, y + 34], fill="#F8F9F9")
    text((cols[0], y), mcu, F_TABLE, "#1B1B1B")
    text((cols[1], y), mod, F_TABLE, "#1B1B1B")
    text((cols[2], y + 1), cname, F_TABLE, col)
    y += 44

text((TX1 + 18, y + 10), "实物引脚顺序（面对模块，从左到右）", F_HEAD, "#922B21")
notes = [
    "OLED：GND/VCC/SCL/SDA（照片倒放，以丝印为准）",
    "光敏：AO / DO / GND / VCC（DO 不接）",
    "蜂鸣器：VCC / I/O / GND（低电平触发）",
    "电位器：两端 3.3V/GND，中间脚 AO",
    "按键：一端 GPIO，另一端 GND",
    "OLED 若无上拉，SCL/SDA 各加 4.7k 到 3.3V",
    "交叉线无圆点 = 不相连",
]
y += 52
for n in notes:
    text((TX1 + 18, y), n, F_NOTE, "#333333")
    y += 32

text((50, 1530), "接线顺序：3.3V/GND 总线 → OLED VCC/GND → SCL/SDA、AO、I/O、按键；SWD 下载线 PA13/PA14 单独接 ST-Link。上电前用万用表确认 3.3V 与 GND 不短路。", F_NOTE, "#555555")

# ---------------- 文字重叠检查 ----------------
def ov(a, b):
    return not (a[2] <= b[0] + 1 or b[2] <= a[0] + 1 or a[3] <= b[1] + 1 or b[3] <= a[1] + 1)

bad = []
for i in range(len(texts)):
    for j in range(i + 1, len(texts)):
        if ov(texts[i][0], texts[j][0]):
            bad.append((texts[i][1], texts[j][1]))
print("texts", len(texts), "overlaps", len(bad))
for b in bad[:20]:
    print("  overlap:", b)

img.save(os.path.join(OUT, "wiring_actual.png"))
print("saved", os.path.join(OUT, "wiring_actual.png"))
