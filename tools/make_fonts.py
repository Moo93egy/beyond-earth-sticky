#!/usr/bin/env python3
"""Draws the ASCII letters of DejaVu Sans Condensed as 1-bit bitmaps and writes main/st_font_data.c.

E-paper shows text best without grey edges, so FreeType's own black-and-white hinting is used.
Needs Pillow. Usage: make_fonts.py <folder with DejaVuSansCondensed*.ttf> <output file>
"""
import sys
from PIL import Image, ImageDraw, ImageFont

FONTS = [  # name, file, pixel size
    ("st_font_small", "DejaVuSansCondensed.ttf", 17),
    ("st_font_small_bold", "DejaVuSansCondensed-Bold.ttf", 17),
    ("st_font_body", "DejaVuSansCondensed.ttf", 21),
    ("st_font_bold", "DejaVuSansCondensed-Bold.ttf", 21),
    ("st_font_title", "DejaVuSansCondensed-Bold.ttf", 30),
    ("st_font_huge", "DejaVuSansCondensed-Bold.ttf", 60),
]


def main():
    folder, out = sys.argv[1], sys.argv[2]
    text = ["// Made by tools/make_fonts.py from DejaVu Sans Condensed. Do not edit. Licence: assets/font-LICENSE.txt",
            '#include "st_canvas.h"', ""]
    for name, file, size in FONTS:
        font = ImageFont.truetype(f"{folder}/{file}", size)
        ascent, descent = font.getmetrics()
        bits, glyphs = bytearray(), []
        for code in range(32, 127):
            image = Image.new("1", (size * 2, ascent + descent + 4), 0)
            draw = ImageDraw.Draw(image)
            draw.fontmode = "1"
            draw.text((size // 2, 0), chr(code), font=font, fill=1)
            box = image.getbbox() or (size // 2, 0, size // 2, 0)
            x0, y0, x1, y1 = box
            advance = round(font.getlength(chr(code)))
            glyphs.append((len(bits), x1 - x0, y1 - y0, x0 - size // 2, y0, advance))
            for y in range(y0, y1):
                row = [image.getpixel((x, y)) for x in range(x0, x1)]
                for i in range(0, len(row), 8):
                    byte = 0
                    for k, v in enumerate(row[i:i + 8]):
                        byte |= (0x80 >> k) if v else 0
                    bits.append(byte)
        text.append(f"static const uint8_t {name}_bits[] = {{")
        for i in range(0, len(bits), 24):
            text.append("    " + ",".join(f"0x{b:02x}" for b in bits[i:i + 24]) + ",")
        text.append("};")
        text.append(f"static const st_glyph_t {name}_glyphs[95] = {{")
        for i in range(0, 95, 5):
            text.append("    " + " ".join("{%d,%d,%d,%d,%d,%d}," % g for g in glyphs[i:i + 5]))
        text.append("};")
        text.append(f"const st_font_t {name} = {{ {name}_bits, {name}_glyphs, {ascent + descent}, {ascent} }};")
        text.append("")
    open(out, "w").write("\n".join(text))


main()
