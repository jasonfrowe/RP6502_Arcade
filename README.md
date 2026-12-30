# Picocomputer Arcade

Pick a game from the couch, with a gamepad. When you quit the game, you're back here to pick another. For the
[Picocomputer 6502](https://picocomputer.github.io/).

![The Arcade](images/Screenshot.png)

| Gamepad | Keyboard | |
|---|---|---|
| D-pad or stick, left and right | Left, Right | Another game |
| D-pad or stick, up and down; L1, R1 | Up, Down, Page Up, Page Down, Tab | Another section |
| A or Start | Enter, Space | Play |
| Y | F | Make it a favorite, or not any more |
| | Esc | Quit |

The favorites have a section of their own, with a heart, and so do the ten programs played last. In the favorites one
that's let go stays until you leave the section, so you can take it back. After a minute without a touch the covers go by
by themselves; any control brings back what you had chosen, and does nothing else.

## Set it up
1. Unzip `Arcade.zip`, from the [releases](https://github.com/jasonfrowe/RP6502_Arcade/releases), at the root of the USB
   drive. No games are in it: put yours in a folder `Games`. (If you've built it: copy the folder `drive/Arcade`, and
   `Arcade.rp6502` into it.)
2. Change `Arcade/arcade.txt` if your games are elsewhere.
3. On the monitor: `load Arcade/Arcade.rp6502`

### arcade.txt
A `[section]`, and then its folders and programs. A path that begins with `/` is from the drive's root; others are from
the Arcade's own folder. A section with nothing in it isn't shown. At most 8 sections, and 200 programs in all. A line `sound: off` before the first section turns off the
menu's sounds.

    [Games]
    /Games
    [Music & More]
    /MusicTime.rp6502
    /Movies

The Arcade keeps its own files next to it: `favorites.txt`, `recent.txt` and `last.dat`. A program that's gone from the
drive is left out of the first two the next time they're written.

### Start it at power-on
On the monitor: `install Arcade/Arcade.rp6502`, and then `set boot arcade`. That puts a copy in the Picocomputer's own
memory, which looks for its files in the folder `Arcade` at the root of the USB drive. For a new version, `remove arcade`
and install it again. `set boot -` turns it off.

### Add a game
Put the ROM in a folder that's shown: that's all. It appears by its file's name, with a cartridge for a cover. For a
title and a cover, see below.

## The folders and the names
    Arcade/
      Arcade.rp6502
      arcade.txt          where the games are
      info/
        MyGame.txt        its title and so on
        MyGame.cov        its cover
    Games/
      MyGame.rp6502
      MyGame.dat          what the game itself keeps, such as scores: always beside its ROM

**The files in `info` have the ROM's name**, with `.txt` and `.cov` in place of `.rp6502`. They're all in that one folder,
wherever the ROM is. `RPMegaRacer.rp6502` has `RPMegaRacer.txt` and `RPMegaRacer.cov`: rename a ROM, and rename those too.

### The text: MyGame.txt
All lines are optional. There's room for two rows of 38 letters about it. A line `hide` leaves the program out.

    title: My Game
    about: What it is, in a line or two.
    genre: Racing
    year: 2026
    players: 1-2

### The cover: MyGame.cov
The emulator can take the picture. It comes with the [Picocomputer's tools](https://picocomputer.github.io/), as
`rp6502-emu`, and the build of this project has one too. You also need Python with Pillow (`pip install pillow`).

    python3 tools/shots.py MyGame.rp6502 --info /Volumes/USB/Arcade/info

That runs the game for 5 seconds, takes its picture, and writes `MyGame.cov` to that folder; a `MyGame.txt` to fill in
too, if there's none. The `.png` beside it is for you to look at, and can go. Several ROMs at once are fine
(`Games/*.rp6502`): one that has a cover already keeps it, unless you say `--force`.

If the title screen isn't there yet, wait longer. If the game looks better than its title, play a little first:

    python3 tools/shots.py MyGame.rp6502 --info info --force --wait 12
    python3 tools/shots.py MyGame.rp6502 --info info --force --press "enter 2 right right 1.5"
    python3 tools/shots.py MyGame.rp6502 --info info --force --press "pad:start 3 pad:a"

`--press` comes after the wait: a word is a key to tap, `pad:` a button of a gamepad, and a number so many seconds. If the
emulator isn't found, add `--emu PATH`.

The game runs alone in an empty folder, so your scores are safe. One that needs its files (a movie, music) must be
photographed by hand, in its own folder:

    rp6502-emu MyGame.rp6502 --screenshot MyGame.png --frames 300

Any picture can be a cover, from an emulator or not: `python3 tools/covers.py picture.png MyGame.cov`. A cover is 160x120
with 256 colors. A picture of another shape is cut at the sides, or the top and bottom.

## Games
There are covers for these. Jason Rowe's games have a ROM in their releases, and the newest can all be left with a gamepad.

| | |
|---|---|
| [Cosmic Arc](https://github.com/jasonfrowe/RP6502-Cosmic-Arc) | `CosmicArc.rp6502` |
| [Cosmic Arc II](https://github.com/jasonfrowe/RP_CosmicArc_II) | `RP_CosmicArc_II.rp6502` |
| [Galaxy](https://github.com/jasonfrowe/RPGalaxy) | `RPGalaxy.rp6502` |
| [Lode Runner](https://github.com/jasonfrowe/RP6502-LodeRunner) | `LodeRunner.rp6502` |
| [Mega Chopper](https://github.com/jasonfrowe/RPMegaChopper) | `RPMegaChopper.rp6502` |
| [Mega Chopper II](https://github.com/jasonfrowe/RPMegaChopperII) | `RPMegaChopperII.rp6502` |
| [Mega Gamma Force](https://github.com/jasonfrowe/MegaGammaForce) | `MegaGammaForce.rp6502` |
| [Mega Racer](https://github.com/jasonfrowe/RPMegaRacer) | `RPMegaRacer.rp6502` |
| [Mega Raider](https://github.com/jasonfrowe/RPMegaRaider) | `RPMegaRaider.rp6502` |
| [Mega Super Fighter](https://github.com/jasonfrowe/RPMegaFighter) | `rpmegafighter.rp6502` |
| [Sonar](https://github.com/jasonfrowe/RP6502_Sonar) | `RP6502_Sonar.rp6502` |
| [Sopwith](https://github.com/jasonfrowe/RPSopwith) | `RPSopwith.rp6502` |
| [Spacewar](https://github.com/jasonfrowe/RP_SpaceWar) | `RP_SpaceWar.rp6502` |
| [Space Raiders, by Mark Linebaugh](https://github.com/marklinebaugh/RP6502-Space-Raiders) | `raiders.rp6502` |
| [Star Swarms, by vruumllc](https://github.com/vruumllc/RP6502-Star-Swarms) | `star_swarms.rp6502` |
| 180, by WojciechGw (its source isn't on GitHub) | `180.rp6502` |
| [Home Monitor](https://github.com/jasonfrowe/home_monitor) | `homemonitor.rp6502` |
| [MovieTime](https://github.com/jasonfrowe/MovieTime6502) | `MovieTime.rp6502` |
| [MusicTime](https://github.com/jasonfrowe/RP6502_MusicTime) | `MusicTime.rp6502` |

## What a game must do
Quit: `exit(0)`, or a return from `main()`, from something in the game's menu that a gamepad can reach. The firmware then
starts the Arcade again (`RIA_ATTR_LAUNCHER`). A game starts in its own folder, so its scores and settings are where they
always were.

## Build and test
    cmake --preset llvm-mos/Release
    cmake --build --preset llvm-mos/Release
    python3 tests/run.py

Without arguments, `tools/covers.py` makes the covers in `drive/Arcade/info` from the pictures in `covers/`.
`tools/release.py` makes the zip for the USB drive.

## Licence
The Arcade is under the MIT License (`LICENSE`). The big letters are [Barlow](https://github.com/jpt/barlow), under the SIL
Open Font License (`images/OFL.txt`). The files in `tools/` named `rp6502` and `cc65` are the Picocomputer's SDK. The covers show
their games, and belong to who made those.
