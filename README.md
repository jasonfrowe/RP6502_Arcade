# Picocomputer Arcade

Pick a game from the couch, with a gamepad. When you quit the game, you're back here to pick another. For the
[Picocomputer 6502](https://picocomputer.github.io/).

![The Arcade: choosing a game, playing it, and back](images/arcade.gif)

| Gamepad | Keyboard | |
|---|---|---|
| D-pad or stick, left and right | Left, Right | Another game |
| D-pad or stick, up and down; L1, R1 | Up, Down, Page Up, Page Down, Tab | Another section |
| A | Enter, Space | Play |
| Start | M | The game's menu: favorite, and its NFC card |
| Y | F | Make it a favorite, or not any more |
| | Esc | Quit: it asks first |

The favorites have a section of their own, with a heart, and so do the ten programs played last. In the favorites one
that's let go stays until you leave the section, so you can take it back. After a minute without a touch the covers go by
by themselves (the [settings](#settings) can change that); any control brings back what you had chosen, and does nothing else.

## Settings
The gear after the last section. Left and right go through them, and A changes one:

| | |
|---|---|
| Arcade card | Writes an NFC card that brings you back to the Arcade. It's there if the Picocomputer knows NFC readers |
| What's on a card? | Shows which game an NFC card has, without starting it, and one after the other. It's there if the Arcade card is |
| Sounds | Turns the menu's sounds on or off. The games have their own |
| Covers go by | After a minute without a touch, after five, or never |
| Clear favorites | Takes the heart off all games. It asks first |
| Clear recent | Forgets what was played last. It asks first |

## NFC cards
With an [NFC reader](https://picocomputer.github.io/pico.html#near-field-communications-nfc) on the Picocomputer, a tap of a
card starts its game, from the Arcade or from any other program. Press Start on a game for its menu, and choose **Write an
NFC card**. If a card is on the reader already, it asks you to take that one away first, so you don't
lose what's on it; then hold up the card to write. What was on that one is replaced. NTAG215 cards are a good choice.

**Arcade card**, in the [settings](#settings), writes a card that brings you back here from any game, also one that has no way out. The game
ends at once, as if you'd pulled its cartridge.

- A game started by a card in the Arcade comes back here when you quit it. If you tap it inside another game it's the
  Picocomputer that starts it, and it ends at the monitor: tap the Arcade's card instead.
- The card holds the ROM's folder and name. Move or rename the ROM, and write it again.
- A new reader has to be found once: `set nfc 2` on the monitor.

## Set it up
1. Unzip `Arcade.zip`, from the [releases](https://github.com/jasonfrowe/RP6502_Arcade/releases), at the root of the USB
   drive. No games are in it: put yours in a folder `Games`. (If you've built it: copy the folder `drive/Arcade`, and
   `Arcade.rp6502` into it.)
2. Change `Arcade/arcade.txt` if your games are elsewhere.
3. On the monitor: `load Arcade/Arcade.rp6502`

### arcade.txt
A `[section]`, and then its folders and programs. A path that begins with `/` is from the drive's root; others are from
the Arcade's own folder. A section with nothing in it isn't shown. At most 8 sections, and 200 programs in all. A line `sound: off` before the first section turns off the
menu's sounds, until they're changed in the settings.

    [Games]
    /Games
    [Music & More]
    /MusicTime.rp6502
    /Movies

The Arcade keeps its own files next to it: `favorites.txt`, `recent.txt`, `last.dat` and `settings.txt`. A program that's gone from the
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
    by: Somebody Else

`by` shows who made it, in place of the second row. Two more lines, for games that don't do all with a gamepad:

- `keyboard`: it can't be played without one. It says "Keyboard game".
- `no exit`: it's played with a gamepad, but can't be left with one. It says "Exit: Arcade card" if there's an NFC
  reader, and "Exit: Alt+F4" if not.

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
| [6502 Driver](https://github.com/jasonfrowe/RP6502_Driver) | `RP6502_Driver.rp6502` |
| [Astro Wing](https://github.com/jasonfrowe/RP6502_Astro_Wing) | `RP6502_Astro_Wing.rp6502` |
| [Sheepdog](https://github.com/jasonfrowe/RP6502-SheepDog) | `RP6502_SheepDog.rp6502` |
| [Star Hopper](https://github.com/jasonfrowe/RPDemo) | `RPStarHopper.rp6502` |
| [Home Monitor](https://github.com/jasonfrowe/home_monitor) | `homemonitor.rp6502` |
| [MovieTime](https://github.com/jasonfrowe/MovieTime6502) | `MovieTime.rp6502` |
| [MusicTime](https://github.com/jasonfrowe/RP6502_MusicTime) | `MusicTime.rp6502` |

### Games by others
They come from the [Picocomputer's Arcade page](https://picocomputer.github.io/arcade.html), which has more, and where you
can play them in a browser.

**With a gamepad.** None has a way out on it in the game: that's the [Arcade's card](#nfc-cards), or Alt+F4.

| | By | ROM |
|---|---|---|
| [8-Bit Dance Party](https://github.com/rumbledethumps/8bitdanceparty) | Machete, Linus, Paul Fiscarelli | [`danceparty.rp6502`](https://rumbledethumps.github.io/8bitdanceparty/danceparty/danceparty.rp6502) |
| [Attack of the PETSCII Robots](https://github.com/rumbledethumps/PETSCII-Robots) | David Murray | [`robots.rp6502`](https://rumbledethumps.github.io/PETSCII-Robots/robots/robots.rp6502) |
| [Azerfall](https://github.com/brentward/azerfall) | brentward | [`azerfall.rp6502`](https://brentward.github.io/azerfall/azerfall/azerfall.rp6502) |
| [Bad Apple!!](https://github.com/rumbledethumps/badapple) | Rumbledethumps | [`badapple.rp6502`](https://rumbledethumps.github.io/badapple/badapple/badapple.rp6502) |
| [Dig Dug](https://github.com/rumbledethumps/DigDug_cpp_rp6502) | the1Domo | [`digdug.rp6502`](https://rumbledethumps.github.io/DigDug_cpp_rp6502/digdug/digdug.rp6502) |
| [Flappy Coo](https://github.com/picocomputer/flappycoo) | Rumbledethumps | [`flappycoo.rp6502`](https://github.com/picocomputer/flappycoo/releases/latest/download/flappycoo.rp6502) |
| [Fort Apocalypse](https://github.com/rumbledethumps/FortApocalypse) | Steve Hales | [`fort.rp6502`](https://github.com/rumbledethumps/FortApocalypse/releases/latest/download/fort.rp6502) |
| [Pico Mines](https://github.com/Mokona/rp6502-pico-mines) | Mokona | [`pico-mines.rp6502`](https://github.com/Mokona/rp6502-pico-mines/releases/latest/download/pico-mines.rp6502) |
| [Quarry](https://github.com/rumbledethumps/quarry) | Rumbledethumps | [`quarry.rp6502`](https://rumbledethumps.github.io/quarry/quarry/quarry.rp6502) |
| [Space Invaders](https://github.com/ogodfrey/space-invaders-rp6502) | Oliver Godfrey | [`space-invaders.rp6502`](https://github.com/ogodfrey/space-invaders-rp6502/releases/latest/download/space-invaders.rp6502) |
| [Spooky Racers](https://happy-ferret.itch.io/spooky-racers) | Happy-Ferret | `spooky.rp6502`, from its page |
| [Spy vs Spy](https://github.com/WojciechGw/port-Spy-vs-Spy) | WojciechGw | [`spy-vs-spy.rp6502`](https://github.com/WojciechGw/port-Spy-vs-Spy/releases/latest/download/spy-vs-spy.rp6502) |
| [Target Practice](https://github.com/ecdhe42/TargetPracticePC6502) | ecdhe | [`target_practice.rp6502`](https://ecdhe42.github.io/TargetPracticePC6502/target_practice/target_practice.rp6502) |

**With a keyboard.** Alt+F4 is the way out of any. **Two are called `trek.rp6502`**: give them the names below, or they get
no cover.

| | By | ROM |
|---|---|---|
| 180 | WojciechGw | `180.rp6502` |
| [Asteroids](https://github.com/grakoczy/RP6502-asteroids-llvm-mos) | Grzegorz Rakoczy | [`asteroids.rp6502`](https://github.com/grakoczy/RP6502-asteroids-llvm-mos/raw/HEAD/asteroids.rp6502) |
| [Blockout](https://github.com/grakoczy/RP6502-Blockout-llvm-mos) | Grzegorz Rakoczy | [`blockout.rp6502`](https://github.com/grakoczy/RP6502-Blockout-llvm-mos/releases/latest/download/blockout.rp6502) |
| [Colossal Cave Adventure](https://github.com/picocomputer/examples) | Will Crowther, Don Woods | [`adventure.rp6502`](https://picocomputer.github.io/examples/adventure/adventure.rp6502) |
| [Game of Life](https://github.com/grakoczy/picocomputer-game-of-life) | Grzegorz Rakoczy | [`life.rp6502`](https://github.com/grakoczy/picocomputer-game-of-life/raw/HEAD/media/life.rp6502) |
| [Raycasting](https://github.com/grakoczy/RP6502-raycasting-llvm-mos) | Grzegorz Rakoczy | [`raycast.rp6502`](https://github.com/grakoczy/RP6502-raycasting-llvm-mos/releases/latest/download/raycast.rp6502) |
| [Real-Time Star Trek](https://github.com/rumbledethumps/real-time-star-trek) | Martin | [`realtimestartrek.rp6502`](https://rumbledethumps.github.io/real-time-star-trek/trek/trek.rp6502) |
| [River Raid](https://github.com/WojciechGw/port-River-Raid) | WojciechGw | [`riverraid.rp6502`](https://github.com/WojciechGw/port-River-Raid/releases/latest/download/riverraid.rp6502) |
| [Snake](https://github.com/ulften/snake6502) | ulften | [`snake.rp6502`](https://github.com/ulften/snake6502/releases/latest/download/snake.rp6502) |
| [Star Swarms](https://github.com/vruumllc/RP6502-Star-Swarms) | tonyvr | [`star_swarms.rp6502`](https://github.com/vruumllc/RP6502-Star-Swarms/raw/HEAD/star_swarms_cc65/star_swarms.rp6502) |
| [Star Trader](https://github.com/rumbledethumps/star-trader) | Dave Kaufman | [`startrader.rp6502`](https://rumbledethumps.github.io/star-trader/startrader/startrader.rp6502) |
| [Super Star Trek](https://github.com/picocomputer/examples) | Mike Mayfield, Bob Leedom | [`superstartrek.rp6502`](https://picocomputer.github.io/examples/trek/trek.rp6502) |
| [Super Star Trek 64+](https://github.com/rumbledethumps/sst) | Don Lekei | [`sst.rp6502`](https://rumbledethumps.github.io/sst/sst/sst.rp6502) |
| [Tetricks](https://github.com/vruumllc/RP6502-Tetricks) | tonyvr | [`tetricks.rp6502`](https://github.com/vruumllc/RP6502-Tetricks/raw/HEAD/tetricks_llvm-mos/tetricks.rp6502) |
| [The Oregon Trail](https://github.com/ogodfrey/OTrail-rp6502) | Oliver Godfrey | [`oregon.rp6502`](https://github.com/ogodfrey/OTrail-rp6502/releases/latest/download/oregon.rp6502) |

## What a game must do
Quit: `exit(0)`, or a return from `main()`, from something in the game's menu that a gamepad can reach. The firmware then
starts the Arcade again (`RIA_ATTR_LAUNCHER`). A game starts in its own folder, so its scores and settings are where they
always were.

## Build and test
    cmake --preset llvm-mos/Release
    cmake --build --preset llvm-mos/Release
    python3 tests/run.py

Without arguments, `tools/covers.py` makes the covers in `drive/Arcade/info` from the pictures in `covers/`.
`tools/release.py` makes the zip for the USB drive. `tools/make_gif.py` films the GIF above, with the games built in the folders beside this one.

## Licence
The Arcade is under the MIT License (`LICENSE`). The big letters are [Barlow](https://github.com/jpt/barlow), under the SIL
Open Font License (`images/OFL.txt`). The files in `tools/` named `rp6502` and `cc65` are the Picocomputer's SDK. The covers show
their games, and belong to who made those.
