#!/usr/bin/env python3
"""Makes covers: a picture (PNG, JPEG...) becomes a .cov file for the folder Arcade/info. Needs Pillow.

  tools/covers.py                          all of covers/, to drive/Arcade/info
  tools/covers.py picture.png NAME.cov     one

NAME is the ROM's, without .rp6502. A cover is 160x120. Another shape is cut at the right and left, or the top and
bottom; "name@left.png" keeps the left side. A .cov is a palette of 256 colors (RGB555), and then a byte a pixel.
Color 255 is the edge, which the program colors itself."""
import sys
from pathlib import Path
from PIL import Image, ImageOps

ROOT = Path(__file__).resolve().parent.parent
W, H = 160, 120


def cov(picture, to):
    img = Image.open(picture).convert("RGB")
    left = Path(picture).stem.endswith("@left")
    img = ImageOps.fit(img, (W, H), Image.Resampling.LANCZOS, centering=(0 if left else 0.5, 0.5))
    img = img.quantize(255, method=Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
    colors = (img.getpalette() + [0] * 768)[:255 * 3] + [255] * 3
    pixels = bytearray(img.tobytes())
    for x in range(W):
        pixels[x] = pixels[(H - 1) * W + x] = 255
    for y in range(H):
        pixels[y * W] = pixels[y * W + W - 1] = 255
    out = bytearray()
    for r, g, b in zip(*[iter(colors)] * 3):
        out += (r >> 3 | 0x20 | g >> 3 << 6 | b >> 3 << 11).to_bytes(2, "little")
    Path(to).write_bytes(out + pixels)


def main():
    if len(sys.argv) == 3:
        return cov(*sys.argv[1:])
    if len(sys.argv) != 1:
        sys.exit(__doc__)
    for p in sorted((ROOT / "covers").glob("*.png")):
        name = p.stem.split("@")[0]
        cov(p, ROOT / "images/none.cov" if name == "none" else ROOT / f"drive/Arcade/info/{name}.cov")
        print(name)


if __name__ == "__main__":
    main()
