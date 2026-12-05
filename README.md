# gng-recomp

**[Leer en castellano](README.es.md)**

**A native Linux (and Windows) port of the arcade *Ghosts'n Goblins* (Capcom,
1985), built by statically recompiling the original 6809 program to C.**

Not an emulator: the code of the original board has been translated, instruction
by instruction, into C and is compiled as an ordinary Linux program. It plays
exactly like the arcade machine (its memory is checked byte by byte against
MAME) and adds a few modern extras on top.

> **Unofficial fan project.** Not affiliated with or endorsed by Capcom.
> **This repository does not include the game:** you need your own ROMs (the
> contents of the original board's chips). Without them nothing works.

---

## Contents

- [What it is](#what-it-is)
- [Philosophy](#philosophy)
- [How it works](#how-it-works)
- [What you need](#what-you-need)
- [Extras](#extras)
- [Documentation](#documentation)
- [License and copyright](#license-and-copyright)

## What it is

*Ghosts'n Goblins* (*Makaimura* in Japan) is the 1985 Capcom arcade game in
which Sir Arthur fights his way through graveyards, forests and castles to
rescue the princess, losing his armour at the first hit.

gng-recomp runs that original arcade program natively on Linux:

- **The real thing:** same code, same timing, same slowdowns, same bugs. The
  port has been compared with MAME byte by byte, frame by frame.
- **All 14 known versions** of the game in a single executable (world, US,
  Japanese, prototype and bootlegs), selectable from a menu.
- **Modern comforts:** a 16:9 mode that shows more of each level, stereo sound,
  CRT effects, gamepads, remappable controls, a persistent high-score history
  and a menu in English, Spanish and Russian.

## Philosophy

1. **Fidelity first.** The game logic is the original 6809 program, not a
   re-implementation. Nothing about the gameplay is "improved": if the arcade
   machine did it, the port does it. Every change is checked against MAME.
2. **Extras are optional and live outside the game.** 16:9, stereo, CRT
   effects or the high-score history are added *around* the original code.
   With the default settings you get the arcade machine as it was.
3. **No game content in the repository.** Only the tools and the port's own
   code are published. Each user builds the game from their own ROMs; no
   pre-built binaries are distributed, because they would contain the game.
4. **Easy for normal users.** Four packages, a few copy-and-paste commands,
   and an installer that puts the game in your applications menu.

## How it works

```
 your ROMs (gngb.zip ...)
        │
        ▼
 tools/build_versions.py ── identifies each chip by its CRC
        │
        ├─► tools/recomp.py ── translates every 6809 instruction into C
        │                       (full coverage of the ROM, cycle-exact)
        ├─► extracts graphics, sound program and level data
        ▼
 gcc  ──► build/gng  (the game as a native program, all versions inside)
```

- **Main CPU (Motorola 6809):** statically recompiled to C. Every possible
  instruction in the ROM is translated, with exact flags and cycle counts, so
  the timing matches the original board. The small piece of code the game
  copies to RAM and runs from there is handled too.
- **Sound board (Zilog Z80 + 2 × Yamaha YM2203):** emulated, with an FM/SSG
  synthesiser written from scratch and calibrated against MAME.
- **Video:** a re-implementation of the board's tile and sprite hardware,
  verified pixel by pixel against MAME screenshots.
- **Verification:** a headless build plays a recorded game and dumps the RAM
  every frame; the dumps must be identical to MAME's.

The details are in the [development documentation](docs/DEVELOPMENT.md).

## What you need

- A PC with **Linux** (tested on Arch/EndeavourOS, Debian, Ubuntu and Fedora)
  or **Windows** (built with MSYS2). **macOS** should work too (not tested yet).
- The game **ROMs in MAME format**: at least **`gngb.zip`**. The other versions
  are optional; see the [ROMs guide](roms/README.md).
- Build dependencies: a C compiler, `make`, Python 3 with NumPy and Pillow, and
  SDL2. One command per distribution, in the [installation guide](docs/INSTALL.md).

Building everything takes from half a minute to a few minutes. Once built,
`./instalar.sh` installs the game in your applications menu, and the ROMs
and the project folder are no longer needed.

## Extras

| Extra | What it does |
|---|---|
| **14 versions** | World sets 1-4, US (Taito), Japanese revisions A, B, C and G, the prototype and four bootlegs |
| **Version switch mid-game** | Change version during a game: the switch happens when you die or finish the level, and you keep playing in the same place with your lives and score |
| **16:9 mode** | 43 extra pixels of scenery on each side, read from the level map in the ROM; enemies are seen coming in the side margins |
| **Stereo sound** | The board's 12 voices spread across the stereo field (the original is mono), with high-quality resampling |
| **CRT effects** | Scanlines, CRT monitor (slot mask, glow, brightness-dependent beam) and screen curvature, all combinable |
| **Controls** | Keyboard and up to two gamepads, remappable for both players |
| **High-score history** | The top 10 of each version, saved automatically with the initials you enter in the game, marked if cheats were used |
| **Debug mode** | Infinite lives, frozen time, god mode, level select, weapon change and save states, for practice |
| **Loading screen** | Shown while the board runs its memory test, with your own background image if you like |
| **Installer** | Adds the game to your applications menu (Linux) or Start menu (Windows), with its own icon |
| **Languages** | Menus in English, Spanish and Russian; more can be added with a text file |

## Documentation

| Document | Contents |
|---|---|
| [Installation guide](docs/INSTALL.md) | Dependencies, ROMs, building, installing and troubleshooting |
| [User manual](docs/MANUAL.md) | Controls, menu, video modes, high scores, debug mode |
| [ROMs guide](roms/README.md) | The 14 supported versions: what changes in each and curiosities found along the way |
| [Development](docs/DEVELOPMENT.md) | How the port is built: recompiler, verification against MAME, tools, source layout |
| [Hardware notes](docs/HARDWARE.md) | The board, memory maps, RAM variables, DIP switches, level map format |

## License and copyright

The **code of this project** is free software, released under the
**GNU General Public License, version 3 or later**. See [`LICENSE`](LICENSE).

*Ghosts'n Goblins* and *Makaimura* are trademarks of **Capcom**. The game
program, graphics, music and sound belong to their owners and are **not part
of this repository** and are not covered by its license. To play, you must
provide your own ROMs. Builds made from them contain the game itself: they are
for your personal use and must not be shared.

This project relies on the research of the [MAME](https://www.mamedev.org/)
developers, whose `gng` driver is the reference for the hardware and the
version list, and whose emulator was used to verify the port.
