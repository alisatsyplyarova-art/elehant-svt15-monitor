#!/usr/bin/env python3
"""Генератор monitor_fonts.h: сглаженные шрифты (4 бита на точку) с кириллицей.

Запуск: python3 make_fonts.py RobotoCondensed[wght].ttf ../3.2.36/monitor_fonts.h
Нужен Pillow. Шрифт Roboto Condensed распространяется по лицензии SIL OFL 1.1.
"""
import sys
from PIL import Image, ImageDraw, ImageFont

TEXT = ("".join(map(chr, range(0x20, 0x7F))) + "°·³№—…≤≥ЁёΣ"
        + "".join(map(chr, range(0x410, 0x450))))
DIGITS = "0123456789.-"
FONTS = [("F_S", 13, 500, TEXT), ("F_B", 16, 600, TEXT), ("F_M", 18, 500, TEXT),
         ("F_D22", 22, 700, DIGITS), ("F_D28", 28, 700, DIGITS), ("F_D34", 34, 700, DIGITS),
         ("F_D42", 42, 700, DIGITS), ("F_D50", 50, 700, DIGITS)]


def emit(out, path, name, size, weight, chars):
    font = ImageFont.truetype(path, size)
    font.set_variation_by_axes([weight])
    data, table = bytearray(), []
    for ch in sorted(set(chars)):
        adv = round(font.getlength(ch))
        x0, y0, x1, y1 = font.getbbox(ch, anchor="ls")
        w, h = max(0, x1 - x0), max(0, y1 - y0)
        if ch == " ":
            w = h = x0 = y0 = 0
        off = len(data)
        if w and h:
            img = Image.new("L", (w, h), 0)
            ImageDraw.Draw(img).text((-x0, -y0), ch, font=font, fill=255, anchor="ls")
            px = [(v * 15 + 127) // 255 for v in img.tobytes()]
            if len(px) & 1:
                px.append(0)
            data += bytes(px[i] << 4 | px[i + 1] for i in range(0, len(px), 2))
        table.append((ord(ch), off, w, h, x0, y0, adv))
    cap = -font.getbbox("0", anchor="ls")[1]
    out.append(f"static const uint8_t {name}_D[] PROGMEM = {{")
    for i in range(0, len(data), 24):
        out.append(",".join(map(str, data[i:i + 24])) + ",")
    out.append("};")
    out.append(f"static const UiGlyph {name}_G[] PROGMEM = {{")
    for i in range(0, len(table), 6):
        out.append("".join("{%d,%d,%d,%d,%d,%d,%d}," % t for t in table[i:i + 6]))
    out.append("};")
    out.append(f"static const UiFont {name} = {{{name}_D, {name}_G, {len(table)}, {cap}}};\n")
    return len(data) + len(table) * 10


def main():
    src, dst = sys.argv[1:3]
    out = ["// Файл создан tools/make_fonts.py, вручную не править.",
           "// Roboto Condensed, Copyright The Roboto Project Authors, лицензия SIL Open Font License 1.1.",
           "#pragma once", '#include "monitor_canvas.h"', ""]
    total = sum(emit(out, src, *f) for f in FONTS)
    with open(dst, "w", encoding="utf-8", newline="\n") as f:
        f.write("\n".join(out))
    print(f"{dst}: {total} байт во флеш-памяти")


main()
