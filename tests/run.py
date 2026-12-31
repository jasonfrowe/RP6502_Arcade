#!/usr/bin/env python3
"""Runs the Arcade in the emulator on a pretend USB drive, and reads the screen's text. The games are copies of
tests/testgame.c, which writes a byte to played.dat where it runs, and quits. It must have been built.

  tests/run.py"""
import re
import shutil
import subprocess
import sys
import tempfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
BUILD = ROOT / "build/llvm-mos/release"
symbols = subprocess.run([Path.home() / ".rp6502/llvm-mos/bin/llvm-nm", BUILD / "Arcade/Arcade.elf"], capture_output=True, text=True, check=True).stdout
TEXT = 3 * (160 * 120 + 512) + 30 * 80  # In XRAM, see src/xram.h
NAMES = {n: int(a, 16) for a, n in re.findall(r"^(\w+) \w (\w+)$", symbols, re.M)}


def drive(folder, games, arcade="[Games]\n../Games\n", **files):
    (folder / "Arcade/info").mkdir(parents=True)
    for game in games:
        to = folder / f"{game}.rp6502"
        to.parent.mkdir(exist_ok=True)
        shutil.copy(BUILD / "testgame/testgame.rp6502", to)
    shutil.copy(BUILD / "Arcade/Arcade.rp6502", folder / "Arcade")
    if arcade:
        (folder / "Arcade/arcade.txt").write_text(arcade)
    for name, text in files.items():
        (folder / f"Arcade/info/{name}.txt").write_text(text)


def screens(folder, script, *args):
    """Each "look" gives the 5 rows of text."""
    (folder / "s.txt").write_text(script.replace("look", f"dump xram:{TEXT} 400") + "\nrun 60\n" + key("escape") + key("right") + "press enter\nrun 20\nexpect exit 0\n")
    r = subprocess.run([BUILD / "Arcade/rp6502-emu", "Arcade.rp6502", "--mute", "--script", "../s.txt", *(["--", *args] if args else [])], cwd=folder / "Arcade",
                       capture_output=True, text=True, timeout=60)
    assert r.returncode == 0, r.stdout[-300:] + r.stderr
    data = bytes(int(b, 16) for b in re.findall(r"\b[0-9A-F]{2}\b", r.stdout))
    return [[data[at + y * 80:at + y * 80 + 80:2].decode("cp437").replace("\0", " ").strip() for y in range(5)] for at in range(0, len(data), 400)]


def key(name, run=40):
    return f"press {name}\nrun 3\nrelease {name}\nrun {run}\n"


def catalog(folder):
    drive(folder, ["Games/zed", "Games/b", "Games/tool", "One", "Demos/d"],
          "# A comment\n[Games]\n../Games\n../One.rp6502\n../Missing.rp6502\n[Empty]\n../Nothing\n[Demos]\r\n../Demos\r\n",
          zed="title: Alpha\nabout: The first of them all, though its file is the last one\nplayers: 1-2\nyear: 1999\ngenre: Test\n", tool="hide\n")
    a, b, c, d, back = screens(folder, "run 100\nlook\n" + key("right") + "look\n" + key("right") + "look\n" + key("down") + "look\n" + key("up") + "look")
    assert a[1] == "Games  Demos", a
    assert a[2:4] == ["The first of them all, though its file", "is the last one"], a
    assert re.fullmatch(r"Test . 1999 . 1-2 players +Y . 1/3", a[4]), a
    assert [x[4].split()[-1] for x in (b, c, d)] == ["2/3", "3/3", "1/1"], (b, c, d)
    assert back[4].endswith("3/3"), back  # Each section keeps its place


def credits(folder):
    """Who it's by, and that it needs a keyboard"""
    drive(folder, ["Games/a", "Games/b"], a="about: One line, and not a second one, as that's for the name\nby: Somebody Else\nkeyboard\ngenre: Test\nplayers: 1-2\n", b="by: X\nplayers: 1\n")
    a, b = screens(folder, "run 100\nlook\n" + key("right") + "look")
    assert a[3] == "By Somebody Else" and re.fullmatch(r"Test . Needs a keyboard +Y . 1/2", a[4]), a
    assert b[3] == "By X" and b[4].startswith("1 player "), b


def play(folder):
    drive(folder, ["Games/a", "Games/b", "Games/c", "Demos/d"], "[Games]\n../Games\n[Demos]\n../Demos\n")
    a, b = screens(folder, "run 100\n" + key("left") + key("enter", 150) + "look\n" + key("enter", 150) + key("down") + key("enter", 150) + "look")
    assert a[4].endswith(" 3/3") and b[4].endswith(" 1/1"), (a, b)
    assert (folder / "Games/played.dat").read_text() == "xx" and (folder / "Demos/played.dat").read_text() == "x"
    assert (folder / "Arcade/last.dat").read_text() == "Demos\nd.rp6502\n"
    # The next time, it's where it was
    assert screens(folder, "run 100\nlook")[0][4].endswith(" 1/1")


HEART = b"\x03".decode("cp437")


def likes(folder):
    drive(folder, ["Games/a", "Games/b", "Demos/d"], "sound: off\n[Games]\n../Games\n[Demos]\n../Demos\n")
    heart = lambda s: s[4].split()[-2:-1] == [HEART] and "Y" not in s[4].split()
    a, b, c, d, e, f = screens(folder, "run 100\nlook\n" + key("right") + key("f") + "look\n" + key("down") + key("f") + "look\n" + key("down") + "look\n"
                               + key("f") + "look\n" + key("up") + "look")
    assert a[1] == "Games  Demos" and not heart(a), a
    assert b[1] == HEART + "  Games  Demos" and heart(b), b
    assert heart(c) and heart(d) and d[4].endswith("1/2"), (c, d)
    assert not heart(e) and e[4].endswith("1/2"), e  # It stays until one leaves
    assert f[1] == HEART + "  Games  Demos" and f[4].endswith("1/1") and heart(f), f
    assert (folder / "Arcade/favorites.txt").read_text().splitlines()[0].endswith("Demos/d.rp6502")
    # The next time too; and without any, the section goes
    a, b = screens(folder, "run 100\n" + key("up") + "look\n" + key("f") + key("down") + "look")
    assert a[4].endswith("1/1") and heart(a) and b[1] == "Games  Demos", (a, b)


def recent(folder):
    drive(folder, [f"Games/g{n:02}" for n in range(14)])
    script = "run 100\n" + (key("right") + key("enter", 150)) * 12
    a = screens(folder, script + "look")[0]
    assert a[1] == "Recent  Games" and a[4].endswith("13/14"), a
    lines = (folder / "Arcade/recent.txt").read_text().splitlines()
    assert [l[-10:-7] for l in lines] == [f"g{n:02}" for n in range(12, 2, -1)], lines
    # Played from Recent, it goes to the front, and that's where one comes back
    a = screens(folder, "run 100\n" + key("up") + key("right") * 2 + key("enter", 150) + "look")[0]
    assert a[4].endswith("1/10") and (folder / "Arcade/recent.txt").read_text().splitlines()[0].endswith("g10.rp6502"), a


def idle(folder):
    drive(folder, ["Games/a", "Games/b", "Demos/d"], "[Games]\n../Games\n[Demos]\n../Demos\n")
    a, b, c, d, e = screens(folder, "run 100\n" + key("right") + "run 3650\nlook\nrun 300\nlook\nrun 300\nlook\nrun 300\nlook\n" + key("enter") + "look")
    assert [x[4].split()[-1] for x in (a, b, c, d, e)] == ["1/2", "2/2", "1/1", "1/2", "2/2"], (a, b, c, d, e)
    assert not (folder / "Games/played.dat").exists(), "The key that wakes it plays"


def installed(folder):
    # As at power-on: the folder isn't the ROM's, and it may take a while until the drive is there
    drive(folder, ["Games/a", "Games/b"], None)
    (folder / "Else").mkdir()
    (folder / "Else/arcade.txt").write_text("[Games]\n../Games\n")
    a = screens(folder, "run 100\nlook", "../Else/")[0]
    assert a[1] == "Games" and a[4].endswith(" 1/2"), a
    a, b = screens(folder, "run 100\nlook\nrun 700\nlook", "../Gone/")
    assert a[2].startswith("Looking for") and b[1] == "", (a, b)


def few(folder):
    # Two don't go round, and one neither
    drive(folder, ["Games/a", "Games/b", "Demos/d"], "[Games]\n../Games\n[Demos]\n../Demos\n")
    a, b, c = screens(folder, "run 100\n" + key("left") + "look\n" + key("right") * 3 + "look\n" + key("down") + key("right") + key("left") + "look")
    assert [x[4].split()[-1] for x in (a, b, c)] == ["1/2", "2/2", "1/1"], (a, b, c)


def many(folder):
    drive(folder, [f"Games/game{n:03}" for n in range(210)], None or "[Games]\n../Games\n", game007="title: " + "Long " * 60 + "\nabout: " + "word" * 30)
    (folder / "Arcade/info/game001.cov").write_bytes(b"short")
    a, b = screens(folder, "run 900\nlook\n" + "press right\nrun 300\nrelease right\nrun 60\nlook")
    assert a[4].endswith(" 1/200"), a
    assert int(b[4].split()[-1].split("/")[0]) > 20, b


def leaving(folder):
    """Esc asks. It takes a choice to leave: more of Esc, or Enter, only goes back"""
    drive(folder, ["Games/a", "Games/b"], "[Games]\n../Games\n")
    script = ["run 100\n" + key("right"), key("escape"), key("escape"), key("escape") * 6, key("escape") + key("enter"), key("escape") + key("right") + key("left") + key("enter"),
              key("escape") + key("right") + key("escape"), key("escape") + key("f"), "run 3650\n", key("escape")]
    asks = lambda s: s[3].split() == ["STAY", "QUIT"]
    looks = screens(folder, "look\n".join(script) + "look")
    assert [asks(s) for s in looks] == [False, True] + [False] * 5 + [True, False, False], looks
    assert [s[4].split()[-1] for s in looks if not asks(s)] == ["2/2"] * 6 + ["1/2", "2/2"], looks  # The covers went by, and Esc woke it
    assert not (folder / "Games/played.dat").exists(), "Enter in the question plays"
    # A gamepad's B goes back too, and does nothing else
    pad = "pad 0 connect western sticks\nrun 100\n"
    b = "pad 0 press b\nrun 4\npad 0 release b\nrun 20\n"
    assert [asks(s) for s in screens(folder, pad + b + "look\n" + key("escape") + "look\n" + b + "look")] == [False, True, False]


def nothing(folder):
    drive(folder, [], None)
    a = screens(folder, "run 60\nlook")[0]
    assert a[4].endswith(" 1/1") and not a[2], a  # Without arcade.txt it shows its own folder, and that's itself
    (folder / "Arcade/arcade.txt").write_text("[Games]\n../Gone\n")
    a, b, c = screens(folder, "run 60\n" + key("enter") + key("right") + "look\n" + key("escape") + "look\n" + key("escape") + "look")
    assert a[2].startswith("arcade.txt says") and b[3].endswith("QUIT") and c == a, (a, b, c)


def compiler(_):
    r = subprocess.run([sys.executable, ROOT / "tools/check_flags.py", BUILD / "Arcade/Arcade.elf"], capture_output=True, text=True)
    assert r.returncode == 0, r.stdout + r.stderr


def run(test):
    with tempfile.TemporaryDirectory() as folder:
        try:
            test(Path(folder))
        except AssertionError as e:
            return e


TESTS = (catalog, credits, play, likes, recent, idle, installed, few, many, leaving, nothing, compiler)
failed = 0
with ThreadPoolExecutor(4) as pool:
    for test, error in zip(TESTS, pool.map(run, TESTS)):
        print("FAIL" if error else "ok  ", test.__name__, error or "")
        failed |= error is not None
sys.exit(failed)
