#!/usr/bin/env python3
"""Makes covers with the emulator: runs each game a while, takes its picture, and writes its .cov, .png and .txt.
README.md, "The cover", explains it. Needs Pillow.

  tools/shots.py Games/*.rp6502 --info Arcade/info
  tools/shots.py MyGame.rp6502 --info Arcade/info --force --wait 8 --press "enter 2 right right pad:a 1.5" """
import argparse
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

import covers


def find_emulator():
    built = sorted(covers.ROOT.glob("build/*/release/Arcade/rp6502-emu*"))
    return shutil.which("rp6502-emu") or (str(built[0]) if built else None)


def script(wait, press):
    lines = ["pad 0 connect sticks"] if "pad:" in press else []
    lines.append(f"run {max(1, round(wait * 60))}")
    for word in press.split():
        try:
            lines.append(f"run {max(1, round(float(word) * 60))}")
            continue
        except ValueError:
            pass
        what = f"pad 0 {{}} {word[4:]}" if word.startswith("pad:") else f"{{}} {word}"
        lines += [what.format("press"), "run 5", what.format("release"), "run 10"]
    return "\n".join(lines + ['shot "shot.png"']) + "\n"


def shoot(emulator, rom, lines, info):
    # Alone in a folder, as games write their scores beside them
    with tempfile.TemporaryDirectory() as folder:
        folder = Path(folder)
        shutil.copy(rom, folder)
        (folder / "shot.txt").write_text(lines)
        r = subprocess.run([emulator, rom.name, "--mute", "--script", "shot.txt"], cwd=folder, capture_output=True, text=True)
        if not (folder / "shot.png").exists():
            return r.stderr.strip().split("\n")[0] or "no picture"
        shutil.copy(folder / "shot.png", info / f"{rom.stem}.png")
    covers.cov(info / f"{rom.stem}.png", info / f"{rom.stem}.cov")
    text = info / f"{rom.stem}.txt"
    if not text.exists():
        text.write_text(f"title: {rom.stem}\nabout: \ngenre: \nyear: \nplayers: 1\nby: \n")
    return None


def main():
    ap = argparse.ArgumentParser(description="Makes covers for the Arcade with the emulator.")
    ap.add_argument("roms", nargs="+", type=Path, metavar="ROM")
    ap.add_argument("--info", type=Path, required=True, help="the Arcade's folder info, on the USB drive or elsewhere")
    ap.add_argument("--wait", type=float, default=5, help="seconds before the picture, or before --press (default 5)")
    ap.add_argument("--press", default="", help='keys to tap, pad:BUTTON, and seconds to wait: "enter 2 pad:a 1.5"')
    ap.add_argument("--force", action="store_true", help="a new cover for those that have one")
    ap.add_argument("--emu", default=find_emulator(), help="the emulator, rp6502-emu")
    args = ap.parse_args()
    if not args.emu:
        sys.exit("rp6502-emu isn't found: say where it is with --emu")
    args.info.mkdir(parents=True, exist_ok=True)
    failed = False
    for rom in args.roms:
        if rom.name.startswith(".") or rom.is_dir():
            continue
        if not rom.exists():
            print(f"{rom}: isn't there")
            failed = True
            continue
        if (args.info / f"{rom.stem}.cov").exists() and not args.force:
            print(f"{rom.stem}: has a cover")
            continue
        error = shoot(str(Path(args.emu).resolve()), rom, script(args.wait, args.press), args.info)
        print(f"{rom.stem}: {error or 'done'}")
        failed |= error is not None
    sys.exit(failed)


if __name__ == "__main__":
    main()
