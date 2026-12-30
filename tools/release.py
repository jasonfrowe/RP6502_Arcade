#!/usr/bin/env python3
"""Makes release/Arcade.zip, to unzip at the root of a USB drive: drive/, and the ROM that's been built."""
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
ROM = ROOT / "build/llvm-mos/release/Arcade/Arcade.rp6502"
if not ROM.exists():
    sys.exit("Build the llvm-mos/Release preset first")
(ROOT / "release").mkdir(exist_ok=True)
with zipfile.ZipFile(ROOT / "release/Arcade.zip", "w", zipfile.ZIP_DEFLATED) as z:
    z.write(ROM, "Arcade/Arcade.rp6502")
    for p in sorted((ROOT / "drive").rglob("*")):
        if p.is_file() and not p.name.startswith("."):
            z.write(p, p.relative_to(ROOT / "drive"))
    z.write(ROOT / "LICENSE", "Arcade/LICENSE.txt")
    z.write(ROOT / "images/OFL.txt", "Arcade/OFL.txt")
    print(f"{len(z.namelist())} files")
