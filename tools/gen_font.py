# -*- coding: utf-8 -*-
"""生成 OLED 字库：ASCII 8x16（沿用江科大标准字模）+ 中文 16x16（黑体）。"""
import os, re
from PIL import Image, ImageDraw, ImageFont

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SRC_FONT = os.path.join(ROOT, "Core", "Src", "oled_font.c")
CN_FONT = os.environ.get("LIGHT_RECORDER_CJK_FONT", r"C:\Windows\Fonts\simhei.ttf")

# 覆盖 UI 中会用到的全部汉字（脚本末尾会再次核对源码）
CHARS = (
    "光照记录仪智能当前等级弱中强阈值设置时间日期定启停查看历史清除保存返回菜单开关使用禁止告警关于版本主控系统任务库自由度快速校准遮住传感器按手电照射完成失败请重试再次确认已取消无数据第条起始最新星期周一二三四五六日月份秒年小累计长按中停并开始模式下手动电位器调节切换下一个上是否满无先启用关闭自动作者硬件软件优先级中断调度堆栈内存闪存高低范围操作读取成功等待正常亮暗室内现场验收"
)

def parse_ascii(path):
    text = open(path, encoding="utf-8", errors="ignore").read()
    start = text.index("oled_font8x16")
    end = text.index("};", start)
    block = text[text.index("{", start) + 1:end]
    nums = [int(x, 16) for x in re.findall(r"0x([0-9A-Fa-f]{2})", block)]
    if len(nums) < 95 * 16:
        raise SystemExit(f"ASCII byte count {len(nums)} < {95*16}")
    return [nums[i * 16:(i + 1) * 16] for i in range(95)]

def render_cn(ch, font):
    img = Image.new("L", (16, 16), 0)
    d = ImageDraw.Draw(img)
    bbox = d.textbbox((0, 0), ch, font=font)
    w = bbox[2] - bbox[0]
    h = bbox[3] - bbox[1]
    x = (16 - w) // 2 - bbox[0]
    y = (16 - h) // 2 - bbox[1]
    d.text((x, y), ch, font=font, fill=255)
    px = img.load()
    data = []
    for col in range(16):
        b0 = 0
        b1 = 0
        for row in range(8):
            if px[col, row] >= 110:
                b0 |= (1 << row)
        for row in range(8):
            if px[col, row + 8] >= 110:
                b1 |= (1 << row)
        data.append(b0)
        data.append(b1)
    return data

def collect_source_chars():
    """扫描 Core/Src 下所有字符串字面量中的非 ASCII 字符，避免 UI 缺字。"""
    chars = set()
    src_dir = os.path.join(ROOT, "Core", "Src")
    for name in os.listdir(src_dir):
        if not name.endswith(".c"):
            continue
        text = open(os.path.join(src_dir, name), encoding="utf-8", errors="ignore").read()
        for lit in re.findall(r'"((?:[^"\\]|\\.)*)"', text):
            for ch in lit:
                if ord(ch) > 0x7F:
                    chars.add(ch)
    return chars

def main():
    ascii_glyphs = parse_ascii(SRC_FONT)
    font = ImageFont.truetype(CN_FONT, 16)

    all_chars = collect_source_chars()
    seen = sorted(all_chars, key=lambda c: ord(c))

    cn = [(ord(ch), ch, render_cn(ch, font)) for ch in seen]

    hdr = []
    hdr.append("#ifndef OLED_FONT_H")
    hdr.append("#define OLED_FONT_H")
    hdr.append("")
    hdr.append("#include <stdint.h>")
    hdr.append("")
    hdr.append("#define OLED_ASCII_FIRST  0x20")
    hdr.append("#define OLED_ASCII_LAST   0x7E")
    hdr.append("#define OLED_ASCII_COUNT  (OLED_ASCII_LAST - OLED_ASCII_FIRST + 1)")
    hdr.append("")
    hdr.append("/* ASCII 8x16 点阵，列优先：每列 2 字节（上 8 行 / 下 8 行） */")
    hdr.append("extern const uint8_t oled_font8x16[OLED_ASCII_COUNT][16];")
    hdr.append("")
    hdr.append("typedef struct")
    hdr.append("{")
    hdr.append("    uint32_t code;      /* Unicode 码点 */")
    hdr.append("    uint8_t  data[32];  /* 16x16 点阵，列优先 */")
    hdr.append("} oled_cn_glyph_t;")
    hdr.append("")
    hdr.append("extern const oled_cn_glyph_t oled_cn_font[];")
    hdr.append("extern const uint16_t oled_cn_font_count;")
    hdr.append("")
    hdr.append("#endif /* OLED_FONT_H */")
    open(os.path.join(ROOT, "Core", "Inc", "oled_font.h"), "w", encoding="utf-8", newline="\n").write("\n".join(hdr) + "\n")

    src = []
    src.append('#include "oled_font.h"')
    src.append("")
    src.append("/* 标准 8x16 ASCII 字模（0x20~0x7E） */")
    src.append("const uint8_t oled_font8x16[OLED_ASCII_COUNT][16] =")
    src.append("{")
    for i, g in enumerate(ascii_glyphs):
        hexs = ",".join(f"0x{b:02X}" for b in g)
        src.append(f"    {{ {hexs} }}, /* 0x{0x20+i:02X} */")
    src.append("};")
    src.append("")
    src.append("/* 中文 16x16 点阵（黑体，按 Unicode 排序） */")
    src.append("const oled_cn_glyph_t oled_cn_font[] =")
    src.append("{")
    for code, ch, data in cn:
        hexs = ",".join(f"0x{b:02X}" for b in data)
        src.append(f"    {{ 0x{code:04X}, {{ {hexs} }} }}, /* {ch} */")
    src.append("};")
    src.append("")
    src.append(f"const uint16_t oled_cn_font_count = {len(cn)};")
    src.append("")
    open(os.path.join(ROOT, "Core", "Src", "oled_font.c"), "w", encoding="utf-8", newline="\n").write("\n".join(src) + "\n")

    print("ASCII:", len(ascii_glyphs), "CN:", len(cn))
    print("chars:", "".join(seen))
    print("missing from font:", "".join(ch for ch in seen if not render_cn(ch, font)))

if __name__ == "__main__":
    main()
