#!/usr/bin/env python3
"""Films the Arcade for README.md and for Discord (10 MB at most, free): images/arcade.gif.

  tools/make_gif.py [--sheet FILE]     --sheet: a picture of every eighth frame, to look it over

It runs on a pretend USB drive with the real games, which must have been built in the folders beside this one.
Filmed at 20 frames a second, in one take: a look around, a heart, a game, and back, an NFC card, and the settings.
It films the build of the tests, as that has a pretend NFC reader. Needs numpy and Pillow.
"""
import argparse
import shutil
import struct
import subprocess
import tempfile
from pathlib import Path

import numpy as np
from PIL import GifImagePlugin, Image

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build/llvm-mos/release/Arcade"
OUT = ROOT / "images/arcade.gif"
EVERY = 3  # of the 60 frames a second
ZOOM = 2

GAMES = {"RP6502-Cosmic-Arc": "CosmicArc", "RP_CosmicArc_II": "", "RP6502-LodeRunner": "LodeRunner", "RPMegaChopper": "", "RPMegaChopperII": "",
         "RPMegaFighter": "rpmegafighter", "MegaGammaForce": "", "RPMegaRacer": "", "RPMegaRaider": "", "RP6502_Sonar": "", "RPSopwith": "",
         "RP_SpaceWar": "", "RP6502_Driver": "", "RP6502_Astro_Wing": "", "RP6502-SheepDog": "RP6502_SheepDog", "RPDemo": "RPStarHopper"}
OTHERS = {"RPGalaxy": ("RPGalaxy", "Demos"), "RP6502_MusicTime": ("MusicTime", ""), "home_monitor": ("homemonitor", "Utility"),
          "MovieTime6502": ("MovieTime", "Movies")}

# What's pressed, the frames until the next, and for how many of them it's held (6 if it doesn't say). CARD: one is held up
TAKE = [("", 48), ("right", 33), ("right", 33), ("right", 36), ("y", 48), ("right", 24), ("right", 24), ("right", 36),
        ("down", 42), ("down", 45), ("up", 21), ("up", 33),
        ("a", 105), ("a", 54), ("up", 51, 51), ("right", 171, 171), ("start", 45), ("down", 27), ("a", 60), ("b", 30), ("a", 111),
        ("right", 33), ("right", 48),
        ("start", 45), ("down", 30), ("a", 66), ("CARD", 78), ("b", 33),
        ("up", 21), ("up", 21), ("up", 60), ("right", 54), ("right", 36), ("right", 54)]


def rom(repo, name):
    return ROOT.parent / repo / f"build/llvm-mos/release/{name}/{name}.rp6502"


def drive(folder):
    shutil.copytree(ROOT / "drive/Arcade", folder / "Arcade")
    for end in "rp6502", "sym":
        shutil.copy(BUILD.parent / f"nfctest/nfctest.{end}", folder / f"Arcade/Arcade.{end}")
    # The emulator's drive has no root to begin a path with
    paths = folder / "Arcade/arcade.txt"
    paths.write_text(paths.read_text().replace("\n/", "\n../"))
    for repo, (name, to) in {**{r: (n or r, "Games") for r, n in GAMES.items()}, **OTHERS}.items():
        (folder / to).mkdir(exist_ok=True)
        shutil.copy(rom(repo, name), folder / to)


def film(folder):
    lines, n = ["pad 0 connect western sticks", "run 110"], 0
    for button, frames, *held in TAKE:
        if button == "CARD":
            lines.append("poke fake_state 6")
            button = ""
        if button:
            lines.append(f"pad 0 press {button}")
        for k in range(round(frames / EVERY)):
            if button and k == (held[0] if held else 6) // EVERY:
                lines.append(f"pad 0 release {button}")
            n += 1
            lines += [f'shot "{folder}/{n:04}.png"', f"run {EVERY}"]
        if button:
            lines.append(f"pad 0 release {button}")
    (folder / "s.txt").write_text("\n".join(lines) + "\n")
    subprocess.run([BUILD / "rp6502-emu", "Arcade.rp6502", "--mute", "--script", "../s.txt"], cwd=folder / "Arcade", check=True)
    return n


def load(path):
    a = np.asarray(Image.open(path).convert("RGB")).astype(np.uint32)
    a = a[::a.shape[0] // 240, ::a.shape[1] // 320]
    return a[..., 0] << 16 | a[..., 1] << 8 | a[..., 2]


def save(pictures):
    """Each picture has a palette of its own, for the pixels that have changed. The others aren't stored."""
    frames, before = [], None
    for now in pictures:
        changed = np.ones(now.shape, bool) if before is None else now != before
        before = now
        if not changed.any():
            frames[-1][1] += EVERY
            continue
        ys, xs = np.nonzero(changed)
        y, x, y2, x2 = ys.min(), xs.min(), ys.max() + 1, xs.max() + 1
        part, changed = now[y:y2, x:x2], changed[y:y2, x:x2]
        rgb = np.stack([part[changed] >> 16, part[changed] >> 8 & 255, part[changed] & 255], -1).astype(np.uint8)[None]
        q = Image.fromarray(rgb).quantize(255, Image.Quantize.MEDIANCUT, dither=Image.Dither.NONE)
        index = np.full(part.shape, 255, np.uint8)
        index[changed] = np.asarray(q)[0]
        im = Image.fromarray(index.repeat(ZOOM, 0).repeat(ZOOM, 1), "P")
        im.putpalette((q.getpalette() + [0] * 768)[:768])
        frames.append([im, EVERY, (int(x) * ZOOM, int(y) * ZOOM)])
    with open(OUT, "wb") as f:
        f.write(b"GIF89a" + struct.pack("<HH", 320 * ZOOM, 240 * ZOOM) + b"\0\0\0" + b"\x21\xff\x0bNETSCAPE2.0\x03\x01\0\0\0")
        for im, ticks, at in frames:
            for block in GifImagePlugin.getdata(im, at, duration=round(ticks * 1000 / 60), transparency=255, disposal=1, include_color_table=True, optimize=False):
                f.write(block)
        f.write(b";")
    return frames


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--sheet")
    args = ap.parse_args()
    with tempfile.TemporaryDirectory() as t:
        folder = Path(t)
        drive(folder)
        n = film(folder)
        save([load(folder / f"{k:04}.png") for k in range(1, n + 1)])
    if args.sheet:  # From the GIF itself, so its faults would show
        with Image.open(OUT) as g:
            fs = range(0, g.n_frames, 8)
            o = Image.new("RGB", (6 * 324, (len(fs) + 5) // 6 * 244))
            for i, k in enumerate(fs):
                g.seek(k)
                o.paste(g.convert("RGB").resize((320, 240), 0), (i % 6 * 324, i // 6 * 244))
            o.save(args.sheet)
    print(f"{OUT.relative_to(ROOT)}: {n * EVERY / 60:.1f} s, {OUT.stat().st_size / 1e6:.1f} MB")


if __name__ == "__main__":
    main()
