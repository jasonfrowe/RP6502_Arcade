#!/usr/bin/env python3
"""Runs the Arcade in the emulator on a pretend USB drive, and reads the screen's text. The games are copies of
tests/testgame.c, which writes a byte to played.dat where it runs, and quits. It must have been built.

  tests/run.py"""
import os
import re
import shutil
import subprocess
import sys
import tempfile
import traceback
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


GEAR = b"\x0F".decode("cp437")


def session(folder, script, *args):
    """What the dumps of the script gave. A "look" is the text on the screen. At the end it quits."""
    (folder / "s.txt").write_text(script.replace("look", f"dump xram:{TEXT} 400") + "\nrun 60\n" + key("escape") + key("right") + "press enter\nrun 20\nexpect exit 0\n")
    r = subprocess.run([BUILD / "Arcade/rp6502-emu", "Arcade.rp6502", "--mute", "--script", "../s.txt", *(["--", *args] if args else [])], cwd=folder / "Arcade",
                       capture_output=True, text=True, timeout=60)
    assert r.returncode == 0, r.stdout[-300:] + r.stderr
    return bytes(int(b, 16) for b in re.findall(r"\b[0-9A-F]{2}\b", r.stdout))


def screens(folder, script, *args):
    """Each "look" gives the 5 rows of text. The gear of the settings is taken off the sections."""
    data = session(folder, script, *args)
    looks = [[data[at + y * 80:at + y * 80 + 80:2].decode("cp437").replace("\0", " ").strip() for y in range(5)] for at in range(0, len(data), 400)]
    for look in looks: look[1] = look[1].removesuffix(GEAR).rstrip()
    return looks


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
    """Who it's by, and that it's a keyboard game"""
    drive(folder, ["Games/a", "Games/b"], a="about: One line, and not a second one, as that's for the name\nby: Somebody Else\nkeyboard\ngenre: Test\nplayers: 1-2\n", b="by: X\nplayers: 1\n")
    a, b = screens(folder, "run 100\nlook\n" + key("right") + "look")
    assert a[3] == "By Somebody Else" and re.fullmatch(r"Test . Keyboard game +Y . 1/2", a[4]), a
    assert b[3] == "By X" and b[4].startswith("1 player "), b


def ways_out(folder):
    """Played with a gamepad, and left with the card if there's a reader. What's no room for goes, but not that"""
    more = dict(a="genre: Test\nno exit\n", b="genre: Adventure\nyear: 1999\nplayers: 1-2\nno exit\n", c="genre: Adventure\nyear: 1999\nplayers: 1-2\n")
    with_reader(folder, ["Games/a", "Games/b", "Games/c"], **more)
    right = key("right")
    a, b, c, gone = screens(folder, "run 100\nlook\n" + right + "look\n" + right + "look\n" + right + "poke fake_state 3\nrun 5\nlook")
    for look, text in ((a, "Test . Exit: Arcade card"), (b, "Adventure . Exit: Arcade card"), (c, "Adventure . 1999 . 1-2 players"), (gone, "Test . Exit: Alt.F4")):
        assert re.fullmatch(text + " +Y . [123]/3", look[4]), look
    drive(folder / "none", ["Games/a", "Games/b"], **more)
    a, b = screens(folder / "none", "run 100\nlook\n" + right + "look")
    assert re.fullmatch("Test . Exit: Alt.F4 +Y . 1/2", a[4]) and re.fullmatch("Adventure . Exit: Alt.F4 +Y . 2/2", b[4]), (a, b)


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
    a, b, c, d, e, f = screens(folder, "run 100\nlook\n" + key("right") + key("f") + "look\n" + key("down") + key("f") + "look\n" + key("down") * 2 + "look\n"
                               + key("f") + "look\n" + key("up") * 2 + "look")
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


# ---- NFC: the program is nfctest, with the reader of fakenfc.c. Its names work in the scripts ----

def tag(text, wide=False, before=b""):
    """What's on a card with this text, as phones write it too"""
    t = text.encode("utf-16" if wide else "ascii")
    m = bytes([0xD1, 1, len(t) + 3, ord("T"), 0x82 if wide else 2]) + b"en" + t
    return bytes([4, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 0xFE, 0xE1, 0x10, 0x3E, 0]) + before + bytes([3, len(m)]) + m + b"\xFE"


def put(data, run=20):
    """A card on the reader"""
    return f"poke fake_tag {' '.join(map(str, data))}\npoke fake_tag_size {len(data)} 0\npoke fake_state 6\nrun {run}\n"


AWAY = "poke fake_state 4\nrun 50\n"
OTHER = tag("/Nothing.rp6502")


def with_reader(folder, *args, **more):
    drive(folder, *args, **more)
    for end in ("rp6502", "sym"):
        shutil.copy(BUILD / f"nfctest/nfctest.{end}", folder / f"Arcade/Arcade.{end}")


def menu(folder):
    """Start opens it and doesn't play. Without the device there's only the one line"""
    drive(folder, ["Games/a", "Games/b"])
    pad = lambda b: f"pad 0 press {b}\nrun 4\npad 0 release {b}\nrun 30\n"
    a, b, c, d, e = screens(folder, "pad 0 connect western sticks\nrun 100\n" + pad("start") + "look\n" + pad("down") + pad("a") + "look\n" + pad("start") + "look\n"
                            + pad("b") + "look\n" + key("m") + key("m") + "look")
    assert a[2:5] == ["Add to favorites", "", ""], a
    assert b[4].endswith("1/2") and HEART in b[1], b
    assert c[2] == "Remove from favorites", c
    assert d == e == b, (d, e)
    assert not (folder / "Games/played.dat").exists(), "Start plays"


def writing(folder):
    """The card that's there when one decides to write stays as it is: it may be the one that brought us here"""
    with_reader(folder, ["My Games/a b", "My Games/c"], "[Games]\n../My Games\n")
    down, enter = key("down"), key("enter")
    written = "dump fake_written 60\n"
    script = "run 100\n" + AWAY + put(OTHER) + key("m") + "look\n" + down + enter + "look\npeek fake_writes 0\n" + AWAY + "look\n" + put(OTHER) + "look\npeek fake_writes 1\n"
    script += enter + AWAY + key("down") + enter + "look\npoke fake_bad 1\n" + put(OTHER) + "run 320\nlook\n" + AWAY + "look\npoke fake_bad 0\n" + put(OTHER) + "look\npeek fake_writes 2\n"
    # Leaving it: a card that comes after isn't written
    script += enter + AWAY + key("up") + key("m") + down + enter + "look\n" + key("escape") + "look\n" + put(OTHER) + "peek fake_writes 2\n" + AWAY + "poke fake_state 3\nrun 9\n" + key("m") + down + enter + "look\n" + key("escape")
    m, remove, hold, done, hold2, failed, again, done2, hold3, back, none = screens(folder, script)
    assert m[2:5] == ["Add to favorites", "Write an NFC card", ""], m
    said = [s[2].split()[0] for s in (remove, hold, done, hold2, failed, again, done2, hold3)]
    assert said == ["It", "For", "Tap", "For", "Take", "For", "Tap", "For"], said
    assert back[4].endswith("1/2") and none[2].startswith("Is it plugged in?"), (back, none)
    for number, arcade in enumerate((False, True)):
        r = session(folder, "run 100\n" + AWAY + (down if arcade else key("m") + down) + enter + put(OTHER) + "dump fake_written 200\n" + key("escape"))
        size = r[1] | r[2] << 8
        assert r[0] == 4 and size < 197, r[:3]
        (Path(os.environ.get("CARDS", folder)) / f"card{number}.bin").write_bytes(tag("")[:16] + r[3:3 + size])
        text = r[3:3 + size]
        assert text[0] == 3 and text[-1] == 0xFE and text[1] == size - 3, text
        assert text.endswith(b'My Games/a b.rp6502"\xFE' if not arcade else b'Arcade/Arcade.rp6502"\xFE'), text
        # And it plays, or not if we're there
        if not arcade: session(folder, "run 100\n" + AWAY + put(tag("")[:16] + text, 200))
        assert (folder / "My Games/played.dat").read_text() == "x"


def settings(folder):
    """The gear at the end. It's reached from either side, and nothing in it is like a game"""
    drive(folder, ["Games/a", "Games/b"], "sound: off\n[Games]\n../Games\n")
    right, enter = key("right"), key("enter")
    a, b, c, d, e, f, g, h, i = screens(folder, "run 100\n" + key("f") + key("down") + "look\n" + enter + "look\n" + right * 2 + "look\n" + enter + "look\n" + enter + right + "look\n"
                                        + key("f") + key("m") + enter + "look\n" + right + "look\n" + key("down") + "look\n" + key("down") + "look")
    assert (folder / "Arcade/settings.txt").read_text() == "sound: on\ncovers: 1\n"
    assert a[2].startswith("The sounds") and a[4].startswith("A: change") and a[4].endswith(" 1/4") and HEART not in a[4], a  # Without an NFC device its setting isn't there
    assert a[:2] == b[:2] and a[1] == HEART + "  Games", b
    assert c[2].startswith("Takes") and d[3].split() == ["KEEP", "CLEAR"], (c, d)
    assert e[2] == "There are none" and e[4].endswith("4/4"), e  # Recent: Enter in the question kept the favorites
    assert f == e, f  # No question for nothing
    assert g[2].startswith("The sounds") and h[1] == HEART + "  Games" and h[4].endswith("1/1"), (g, h)
    # Clearing them
    a, b, c = screens(folder, "run 100\n" + enter + "run 120\n" + key("up") + "look\n" + key("up") * 2 + right * 2 + enter + right + enter + "look\n" + right + enter + right + enter + "look")
    assert a[1] == HEART + "  Recent  Games", a
    assert b[1] == "Recent  Games" and b[2] == "There are none", b
    assert c[1] == "Games" and c[2] == "There are none", c
    assert not (folder / "Arcade/favorites.txt").read_text() and not (folder / "Arcade/recent.txt").read_text()
    # As wide as it gets in the Arcade's own arcade.txt
    shutil.copytree(folder / "Games", folder / "Demos")
    (folder / "Arcade/arcade.txt").write_text("[Games]\n../Games\n[Demos]\n../Demos\n[Music & More]\n../Games\n")
    a = session(folder, "run 100\n" + key("f") + key("enter", 200) + f"dump xram:{TEXT + 80} 80")[::2].decode("cp437")
    assert a == f"\0{HEART} Recent\0\0Games\0\0Demos\0\0Music & More {GEAR}\0".replace(" Recent", "\0Recent").replace(f" {GEAR}", f"\0{GEAR}"), a


def showing(folder):
    """How long until the covers go by: a minute, five, or never. It's kept"""
    drive(folder, ["Games/a", "Games/b"])
    to = key("f") + key("down") + key("right")
    a = screens(folder, "run 100\n" + to + "look\n" + key("enter") + "look\n" + key("enter") + "look\n" + key("enter") + key("enter") + "look")
    assert all(s[2].startswith("The show") for s in a), a
    file = folder / "Arcade/settings.txt"
    assert file.read_text() == "sound: on\ncovers: 5\n"
    (folder / "Arcade/arcade.txt").write_text("[Games]\n../Games\n[Two]\n../Games\n")
    for text, frames, goes in ("covers: 1\n", 3800, True), ("covers: 5\n", 3800, False), ("covers: 5\n", 18200, True), ("covers: off\n", 18200, False):
        file.write_text(text)
        a, b = screens(folder, "run 100\n" + key("right") + f"look\nrun {frames}\nlook\n" + key("right"))
        assert (a[4] != b[4]) == goes, (text, frames, a, b)


def reading(folder):
    """What's on a card, without starting it. Also the one that's there already"""
    with_reader(folder, ["Games/a", "Else/d"], f"[Games]\n{folder.resolve()}/Games\n", a="title: Alpha\n")
    at = str(folder.resolve())
    down, right, enter = key("down"), key("right"), key("enter")
    cards = [tag(f'"{at}/Games/a.rp6502" more'), tag(f"{at}/Else/d.rp6502"), tag(f'"{at}/Arcade/Arcade.rp6502"'), OTHER, tag("")[:16] + b"\x03\x00\xFE", tag(":TOOL"), tag("/" + "long" * 40)]
    start = "run 100\n" + AWAY + down + right + "look\n" + enter + "look\n"
    a, hold, *said, back = screens(folder, start + "".join(put(c, 40) + "look\n" + AWAY for c in cards) + put(cards[0]) + key("escape") + "look")
    assert a[2].startswith("Shows which") and a[4].endswith(" 2/6") and hold[2] == "It doesn't start the game", (a, hold)
    for look, text in zip(said, ("/Games/a", "It's on the drive, but", "/Arcade", "/Nothing.rp6502", "There's no game on", "A program that's", "long"), strict=True):
        assert text in look[2] + look[3], (text, look)
    assert back[4].endswith(" 2/6"), back
    # It was there: read at once, and not started on leaving either
    a, b = screens(folder, "run 5\nwait fake_open_now 1\n" + put(cards[0], 100) + down + right + enter + "look\n" + key("escape", 100) + "look")
    assert "/Games/a" in a[2] + a[3] and b[4].endswith(" 2/6"), (a, b)
    assert not (folder / "Games/played.dat").exists()
    # And after that a tap plays again
    session(folder, "run 100\n" + AWAY + down + right + enter + put(cards[0]) + key("escape") + AWAY + put(cards[0], 200))
    assert (folder / "Games/played.dat").exists()
    a = screens(folder, "run 100\npoke fake_state 3\nrun 9\n" + down + right + enter + "look\n" + key("escape"))[0]
    assert a[2].startswith("Is it plugged in?"), a


def tapping(folder):
    with_reader(folder, ["Games/a", "Games/b c", "Else/d"], "[Games]\n../Games\n")
    at = str((folder / "Games").resolve())
    beeps = lambda good, bad: f"peek fake_good_beeps {good}\npeek fake_bad_beeps {bad}\n"
    played = lambda where: len((folder / where / "played.dat").read_text()) if (folder / where / "played.dat").exists() else 0
    a = session(folder, "run 5\nwait fake_open_now 1\npoke fake_state 6\nrun 100\npeek fake_state 6\n" + "poke fake_state 4\nrun 15\n" + put(tag(f'"{at}/b c.rp6502"')))  # It was there before us: the game that one has just left. And it's misread once
    assert not played("Games")
    # As the Arcade writes it, a phone with UTF-16, and one that isn't in the Arcade
    for n, card in enumerate((tag(f'"{at}/b c.rp6502"'), tag(f"{at}/a.rp6502 more", True), tag(f'"{folder.resolve()}/Arcade/../Games/b c.rp6502"', before=b"\x01\x03\xA0\x0C\x34"))):
        a = screens(folder, "run 100\n" + AWAY + put(card, 200) + "look")[0]
        assert played("Games") == n + 1, n
    assert a[1].startswith("Recent") and (folder / "Arcade/last.dat").read_text() == "Games\nb c.rp6502\n", a
    session(folder, "run 100\n" + AWAY + put(tag(f"{at}/../Else/d.rp6502"), 200))
    assert played("Else") == 1
    # None of these: no such file, a blank card, one that's cut short, and nonsense
    session(folder, "run 100\n" + AWAY + put(OTHER) + beeps(0, 1) + AWAY + put(tag("")[:16] + b"\x03\x00\xFE") + beeps(0, 2) + AWAY + put(OTHER[:30]) + beeps(0, 3) + AWAY
            + put(tag("")[:16] + b"\x55" * 150) + beeps(0, 4) + AWAY + put(tag("/" + "long" * 40)) + beeps(0, 5))
    # The Arcade's own only beeps, and while the Arcade asks something too
    session(folder, "run 100\n" + AWAY + put(tag(f'"{folder.resolve()}/Arcade/Arcade.rp6502"')) + beeps(1, 0))
    assert played("Games") == 3


def compiler(_):
    r = subprocess.run([sys.executable, ROOT / "tools/check_flags.py", BUILD / "Arcade/Arcade.elf"], capture_output=True, text=True)
    assert r.returncode == 0, r.stdout + r.stderr


def run(test):
    with tempfile.TemporaryDirectory() as folder:
        try:
            test(Path(folder))
        except AssertionError as e:
            return f"line {traceback.extract_tb(e.__traceback__)[1].lineno}: {e}"


TESTS = (catalog, credits, ways_out, play, likes, recent, idle, installed, few, many, leaving, nothing, menu, settings, writing, reading, showing, tapping, compiler)
failed = 0
with ThreadPoolExecutor(4) as pool:
    for test, error in zip(TESTS, pool.map(run, TESTS)):
        print("FAIL" if error else "ok  ", test.__name__, error or "")
        failed |= error is not None
sys.exit(failed)
