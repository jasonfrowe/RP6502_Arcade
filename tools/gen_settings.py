#!/usr/bin/env python3
"""Draws the covers of the settings: images/card.cov, read.cov, sound.cov, covers.cov, hearts.cov and recent.cov. Needs Pillow."""
import math
import tempfile
from pathlib import Path
from PIL import Image, ImageDraw
from covers import ROOT, cov

Z = 4  # Drawn larger, and made smaller
AMBER, CYAN, RED, WHITE, DARK = (255, 176, 48), (82, 205, 255), (255, 74, 98), (240, 240, 250), (26, 14, 52)


def sheet():
    img = Image.new("RGB", (160 * Z, 120 * Z))
    d = ImageDraw.Draw(img)
    for y in range(120 * Z):
        t = y / (120 * Z)
        d.line((0, y, 160 * Z, y), fill=(int(34 + 30 * t), int(18 + 12 * t), int(70 + 52 * t)))
    return img, d


def at(*p):
    return [v * Z for v in p]


def waves(d, x, y, color, first, angle=42):
    for i in range(3):
        r = first + i * 10
        d.arc(at(x - r, y - r, x + r, y + r), -angle, angle, fill=color, width=4 * Z)


def heart(d, x, y, size, color):
    points = []
    for i in range(120):
        t = i * math.pi / 60
        points.append(((x + size * math.sin(t) ** 3) * Z, (y - size / 16 * (13 * math.cos(t) - 5 * math.cos(2 * t) - 2 * math.cos(3 * t) - math.cos(4 * t))) * Z))
    d.polygon(points, fill=color)


def card(d):
    d.rounded_rectangle(at(28, 32, 104, 84), 7 * Z, fill=WHITE)
    d.rounded_rectangle(at(28, 32, 104, 46), 7 * Z, fill=AMBER)
    d.rectangle(at(28, 41, 104, 50), fill=AMBER)
    # A joystick
    d.rounded_rectangle(at(50, 70, 82, 77), 2 * Z, fill=DARK)
    d.rectangle(at(64, 58, 68, 71), fill=DARK)
    d.ellipse(at(60, 52, 72, 64), fill=RED)
    waves(d, 102, 58, CYAN, 14)


def read(d):
    """A blank card under a magnifying glass"""
    d.rounded_rectangle(at(30, 30, 106, 82), 7 * Z, fill=WHITE)
    d.rounded_rectangle(at(30, 30, 106, 44), 7 * Z, fill=AMBER)
    d.rectangle(at(30, 39, 106, 48), fill=AMBER)
    for y, x in ((57, 74), (66, 62)):
        d.rounded_rectangle(at(38, y, x, y + 4), 2 * Z, fill=(168, 160, 196))
    d.line(at(112, 80, 128, 96), fill=AMBER, width=9 * Z)
    d.ellipse(at(76, 44, 118, 86), fill=CYAN)
    d.ellipse(at(81, 49, 113, 81), fill=DARK)
    for box in ((89, 55, 105, 65),):  # A question mark
        d.arc(at(*box), 180, 90, fill=WHITE, width=3 * Z)
    d.line(at(97, 63, 97, 69), fill=WHITE, width=3 * Z)
    d.ellipse(at(95, 72, 99, 76), fill=WHITE)


def sound(d):
    d.rectangle(at(42, 48, 58, 72), fill=AMBER)
    d.polygon(at(56, 48, 80, 30, 80, 90, 56, 72), fill=AMBER)
    waves(d, 80, 60, CYAN, 14)


def covers(d):
    """Three covers in a row, and an arrow under them"""
    for x, y, w, h, color in ((18, 36, 34, 27, (120, 60, 130)), (108, 36, 34, 27, (120, 60, 130)), (54, 26, 52, 42, AMBER)):
        d.rounded_rectangle(at(x, y, x + w, y + h), 3 * Z, fill=color)
    d.rectangle(at(58, 30, 102, 64), fill=DARK)
    d.polygon(at(73, 37, 91, 47, 73, 57), fill=CYAN)
    d.rectangle(at(40, 84, 106, 88), fill=CYAN)
    d.polygon(at(104, 76, 120, 86, 104, 96), fill=CYAN)


def hearts(d):
    heart(d, 52, 66, 17, (150, 44, 84))
    heart(d, 108, 66, 17, (150, 44, 84))
    heart(d, 80, 58, 28, RED)


def recent(d):
    x, y = 80, 60
    d.ellipse(at(x - 36, y - 36, x + 36, y + 36), fill=AMBER)
    d.ellipse(at(x - 30, y - 30, x + 30, y + 30), fill=DARK)
    for i in range(12):
        a = i * math.pi / 6
        d.line(at(x + 24 * math.sin(a), y - 24 * math.cos(a), x + 27 * math.sin(a), y - 27 * math.cos(a)), fill=CYAN, width=2 * Z)
    d.line(at(x, y, x, y - 20), fill=WHITE, width=4 * Z)
    d.line(at(x, y, x + 13, y + 8), fill=WHITE, width=4 * Z)
    d.ellipse(at(x - 4, y - 4, x + 4, y + 4), fill=RED)


for draw in (card, read, sound, covers, hearts, recent):
    img, d = sheet()
    draw(d)
    with tempfile.TemporaryDirectory() as folder:
        png = Path(folder) / "a.png"
        img.resize((160, 120), Image.Resampling.LANCZOS).save(png)
        cov(png, ROOT / f"images/{draw.__name__}.cov")
