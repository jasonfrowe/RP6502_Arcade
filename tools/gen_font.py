#!/usr/bin/env python3
"""Makes src/font.h, the big letters. It's in Git, so this is only for changing them. Needs Pillow.

  tools/gen_font.py BarlowSemiCondensed-SemiBold.ttf

They are Barlow (https://github.com/jpt/barlow, SIL Open Font License: images/OFL.txt), in 2 bits a pixel."""
import sys
from pathlib import Path
from PIL import Image, ImageDraw, ImageFont

H = 28
font = ImageFont.truetype(sys.argv[1], 27)
data, at, columns, advance = [], [], [], []
for c in map(chr, range(32, 127)):
    left, _, right, _ = font.getbbox(c, anchor="ls")
    shift = max(0, -left)
    n = (max(right + shift, 1) + 3) // 4
    img = Image.new("L", (n * 4, H))
    ImageDraw.Draw(img).text((shift, 22), c, 255, font=font, anchor="ls")
    at.append(len(data)), columns.append(n), advance.append(round(font.getlength(c)))
    for y in range(H):
        for x in range(0, n * 4, 4):
            b = 0
            for i in range(4):
                b = b << 2 | round(img.getpixel((x + i, y)) / 85)
            data.append(b)
out = f"// Made by tools/gen_font.py. Characters 32 to 126: where the glyph is, its bytes a line, and the pixels to the next\n#ifndef FONT_H\n#define FONT_H\n\n#include <stdint.h>\n\n#define FONT_LINES {H}\n#define FONT_COUNT {len(at)}\n\n"
for name, kind, v in (("at", "uint16_t", at), ("columns", "uint8_t", columns), ("advance", "uint8_t", advance), ("data", "uint8_t", data)):
    out += f"static const {kind} font_{name}[{len(v)}] = {{\n" + "".join("    " + ", ".join(map(str, v[i:i + 24])) + ",\n" for i in range(0, len(v), 24)) + "};\n"
(Path(__file__).parent.parent / "src/font.h").write_text(out + "\n#endif\n")
print(len(data), "bytes")
