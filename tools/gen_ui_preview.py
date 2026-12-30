# -*- coding: utf-8 -*-
"""用真实字库渲染 OLED 界面预览图（128x64 放大 4 倍）。"""
import os
import re
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "docs")
FONT_C = os.path.join(ROOT, "Core", "Src", "oled_font.c")
CN_FONT = r"C:\Windows\Fonts\simhei.ttf"

# ---------------- 解析字库 ----------------
src = open(FONT_C, encoding="utf-8").read()
ascii_part = src.split("const uint8_t oled_font8x16")[1].split("};")[0]
ascii_blocks = re.findall(r"\{([^{}]*?)\}", ascii_part, re.S)
ASCII = []
for b in ascii_blocks:
    nums = [int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]{2})", b)]
    if len(nums) == 16:
        ASCII.append(nums)
assert len(ASCII) >= 95, len(ASCII)

cn_part = src.split("const oled_cn_glyph_t oled_cn_font")[1]
CN = {}
for m in re.finditer(r"\{\s*0x([0-9A-Fa-f]{4})\s*,\s*\{([^{}]*)\}\s*\}", cn_part):
    code = int(m.group(1), 16)
    nums = [int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]{2})", m.group(2))]
    if len(nums) == 32:
        CN[code] = nums
print("ascii", len(ASCII), "cn", len(CN))


class Screen:
    def __init__(self):
        self.img = Image.new("L", (128, 64), 0)
        self.px = self.img.load()

    def pixel(self, x, y, c=255):
        if 0 <= x < 128 and 0 <= y < 64:
            self.px[x, y] = c

    def hline(self, x, y, w, c=255):
        for i in range(w):
            self.pixel(x + i, y, c)

    def fill(self, x, y, w, h, c=255):
        for j in range(h):
            for i in range(w):
                self.pixel(x + i, y + j, c)

    def rect(self, x, y, w, h, c=255):
        self.hline(x, y, w, c)
        self.hline(x, y + h - 1, w, c)
        for j in range(h):
            self.pixel(x, y + j, c)
            self.pixel(x + w - 1, y + j, c)

    def xor_rect(self, x, y, w, h):
        for j in range(h):
            for i in range(w):
                if 0 <= x + i < 128 and 0 <= y + j < 64:
                    self.px[x + i, y + j] ^= 255

    def glyph8(self, x, y, g):
        for col in range(8):
            top, bot = g[col], g[col + 8]
            for row in range(8):
                if top & (1 << row):
                    self.pixel(x + col, y + row)
                if bot & (1 << row):
                    self.pixel(x + col, y + 8 + row)

    def glyph16(self, x, y, g):
        for col in range(16):
            top, bot = g[col * 2], g[col * 2 + 1]
            for row in range(8):
                if top & (1 << row):
                    self.pixel(x + col, y + row)
                if bot & (1 << row):
                    self.pixel(x + col, y + 8 + row)

    def text(self, x, y, s):
        start = x
        for ch in s:
            code = ord(ch)
            if code < 0x80:
                if 0x20 <= code <= 0x7E:
                    self.glyph8(x, y, ASCII[code - 0x20])
                x += 8
            else:
                g = CN.get(code)
                if g:
                    self.glyph16(x, y, g)
                else:
                    self.rect(x, y, 16, 16)
                x += 16
            if x > 128:
                break
        return x - start

    def right(self, xr, y, s):
        width = sum(8 if ord(c) < 128 else 16 for c in s)
        self.text(max(0, xr - width), y, s)

    def centered(self, y, s):
        width = sum(8 if ord(c) < 128 else 16 for c in s)
        self.text(max(0, (128 - width) // 2), y, s)


def home():
    s = Screen()
    s.text(0, 0, "11-01 15:56:52")
    s.text(120, 0, "R")
    s.text(0, 16, "光照:1234 [中]")
    s.text(0, 32, "阈 0800/2500")
    s.text(0, 48, "记录 00:12:34")
    return s


def menu():
    s = Screen()
    s.text(0, 0, "菜单")
    s.right(128, 0, "1/10")
    s.hline(0, 15, 128)
    items = ["阈值设置", "时间设置", "定时设置"]
    for i, it in enumerate(items):
        y = 16 + i * 16
        s.text(6, y, it)
        if i == 1:
            s.xor_rect(0, y, 128, 16)
    return s


def record():
    s = Screen()
    s.text(0, 0, "记录中 ")
    s.text(56, 0, "00:12:34")
    rows = [("弱", "00:03:12", False), ("中", "00:07:20", True), ("强", "00:02:02", False)]
    for i, (lv, t, cur) in enumerate(rows):
        y = 16 + i * 16
        if cur:
            s.text(0, y, ">")
        s.text(8, y, lv)
        s.text(32, y, t)
    return s


def history():
    s = Screen()
    s.text(0, 0, "11-01 15:56:52")
    s.text(0, 16, "弱 ")
    s.text(24, 16, "00:00:12")
    s.right(128, 16, "2/5")
    s.text(0, 32, "中 ")
    s.text(24, 32, "00:00:34")
    s.text(0, 48, "强 ")
    s.text(24, 48, "00:00:56")
    return s


def thresh():
    s = Screen()
    s.text(0, 0, "阈值设置")
    s.right(128, 0, "1/2")
    s.hline(0, 15, 128)
    s.text(0, 16, "弱/中 0800")
    s.xor_rect(0, 16, 112, 16)
    s.text(0, 32, "中/强 2500")
    s.text(0, 48, "光照 1234 [中]")
    return s


def sched():
    s = Screen()
    s.text(0, 0, "定时设置")
    s.text(120, 0, "*")
    s.hline(0, 15, 128)
    s.text(0, 16, "启用:是")
    s.xor_rect(0, 16, 80, 16)
    s.text(0, 32, "开 08:00:00")
    s.text(0, 48, "关 18:00:00")
    return s


screens = [
    ("主页", home()),
    ("菜单", menu()),
    ("记录中", record()),
    ("历史记录", history()),
    ("阈值设置", thresh()),
    ("定时设置", sched()),
]

SCALE = 4
PAD = 30
CELL_W = 128 * SCALE + PAD * 2
CELL_H = 64 * SCALE + PAD * 2 + 46
COLS = 3
ROWS = 2
TITLE_H = 90
W = CELL_W * COLS
H = TITLE_H + CELL_H * ROWS + 20
img = Image.new("RGB", (W, H), "#F7F9F9")
d = ImageDraw.Draw(img)
font_t = ImageFont.truetype(CN_FONT, 40)
font_c = ImageFont.truetype(CN_FONT, 26)
d.text((30, 24), "OLED 界面预览（128×64，实际像素放大 4 倍）", font=font_t, fill="#12334F")

for idx, (name, screen) in enumerate(screens):
    col = idx % COLS
    row = idx // COLS
    ox = col * CELL_W + PAD
    oy = TITLE_H + row * CELL_H + PAD
    # 外壳
    d.rounded_rectangle([ox - 14, oy - 14, ox + 128 * SCALE + 14, oy + 64 * SCALE + 14],
                        radius=18, fill="#1B2631", outline="#0E141A", width=3)
    d.rounded_rectangle([ox - 6, oy - 6, ox + 128 * SCALE + 6, oy + 64 * SCALE + 6],
                        radius=10, fill="#000000")
    big = screen.img.resize((128 * SCALE, 64 * SCALE), Image.NEAREST).convert("RGB")
    img.paste(big, (ox, oy))
    d.text((ox, oy + 64 * SCALE + 24), name, font=font_c, fill="#1B2631")

img.save(os.path.join(OUT, "ui_screens.png"))
print("saved", os.path.join(OUT, "ui_screens.png"), img.size)
