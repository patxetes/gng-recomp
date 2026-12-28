<div align="center">

# 👻 gng-recomp

**The *Ghosts'n Goblins* arcade game (Capcom, 1985) as a native program, recompiled from its original 6809 code**

![C](https://img.shields.io/badge/C-gcc%20%7C%20clang-A8B9CC?logo=c&logoColor=white)
![Python](https://img.shields.io/badge/Python-3-3776AB?logo=python&logoColor=white)
![SDL2](https://img.shields.io/badge/SDL-2-1F4F8F)
![Platforms](https://img.shields.io/badge/platforms-Linux%20%7C%20Windows%20%7C%20macOS-555)
![Version](https://img.shields.io/badge/version-2026.12.28--4-blue)
![Verified](https://img.shields.io/badge/RAM-identical%20to%20MAME-success)
![License](https://img.shields.io/badge/license-GPL--3.0-green)

**[Leer en castellano](README.es.md)**

</div>

This is not an emulator. The original board's program has been translated to C, instruction by
instruction, and is compiled like any other program. It plays exactly like the arcade machine (its
memory is compared byte by byte with MAME) and adds a few modern extras.

> [!IMPORTANT]
> **Unofficial project, not affiliated with Capcom.** This repository **does not include the
> game**: you need your own ROMs (the contents of the original board's chips). It does not work
> without them.

<a id="contents"></a>
## 📑 Contents

- [🎮 What it is](#what-it-is)
- [⚙️ How it works](#how-it-works)
- [✨ Features](#features)
- [🚀 Getting started](#getting-started)
- [🧭 Philosophy](#philosophy)
- [📚 Documentation](#documentation)
- [⚖️ License and copyright](#license)

<a id="what-it-is"></a>
## 🎮 What it is

*Ghosts'n Goblins* (*Makaimura* in Japan) is Capcom's 1985 arcade game in which Sir Arthur crosses
graveyards, forests and castles to rescue the princess, and loses his armour at the first hit.

gng-recomp runs that original program natively:

- **The real game.** Same code, same timing, same slowdowns and same bugs. It has been compared with
  MAME byte by byte, frame by frame.
- **All 14 known versions** in a single executable: world, US, Japanese, prototype and bootlegs,
  chosen from a menu.
- **Modern comforts:** 16:9, stereo sound, CRT monitor effects, gamepads, game recording, video
  export and menus in English, Spanish and Russian.

<a id="how-it-works"></a>
## ⚙️ How it works

When you build it, your ROMs become a normal program. The tools recognise each chip, translate the
processor's code to C and extract the graphics and sound.

```mermaid
flowchart LR
    A["Your ROMs<br/>(gngb.zip...)"] -->|recognises each chip by its CRC| B["build_versions.py"]
    B -->|6809 code| C["recomp.py<br/>6809 → C, cycle-exact"]
    B -->|graphics, sound, maps| D["Data for each version"]
    C --> E["gcc"]
    D --> E
    E --> F["build/gng<br/>the game, native"]
```

| Part of the board | How the port does it |
|---|---|
| 🧠 **Main CPU** (Motorola 6809) | Recompiled to C. Every possible instruction in the ROM, with exact flags and cycles, so the timing matches the board |
| 🔊 **Sound board** (Z80 + 2 × YM2203) | Emulated, with an FM/SSG synthesiser written from scratch and calibrated against MAME |
| 🖼️ **Video** | A reimplementation of the tile and sprite hardware, checked pixel by pixel against MAME captures |
| ✅ **Verification** | A windowless build plays a recorded game and dumps the RAM every frame; it must be identical to MAME's |

The details are in the [development documentation](docs/DEVELOPMENT.md).

### Two ways to build it

| | What you get | Can it be shared? |
|---|---|---|
| 🧱 **Standard** (`make`) | An executable with the game inside, built from your ROMs | ❌ It contains the game |
| ⚙️ **Engine** (`make engine`) | The same port with nothing of the game. It has a small C compiler inside and builds the game from your ROMs the first time you open it | ✅ It contains no game code or data |

Both play exactly the same. The menu says which one you have in **ABOUT**. The engine is what
the [ready-to-use downloads](docs/INSTALL.md#engine-package) are.

<a id="features"></a>
## ✨ Features

| | Feature | What it does |
|---|---|---|
| 🕹️ | **14 versions** | World 1 to 4, US (Taito), Japan A, B, C and G, the prototype and four bootlegs |
| 🔀 | **Version switch mid-game** | The switch happens when you lose a life or finish the level, and you carry on in the same place with your lives and score |
| 🖥️ | **16:9 mode** | 43 extra pixels of scenery on each side, read from the level map in the ROM. With **MARGINS** you choose: exactly like the board, or enemies coming in through the margins (PLAYABLE) and Arthur getting almost to the edge of the picture |
| 🎧 | **Stereo sound** | The board's 12 voices spread in stereo (the original is mono), with high-quality resampling |
| 📺 | **CRT effects** | Scanlines, CRT monitor (mask, glow, beam that widens with brightness) and curvature, combinable |
| 🎮 | **Controls** | Keyboard and up to two gamepads, configurable for both players |
| 🏆 | **High-score history** | The top 10 of each version, saved automatically and marked if cheats were used |
| 🏅 | **Achievements** | [22, each named after a song](docs/MANUAL.md#achievements), and two tables of records: score and fastest level 1. They work in Recomp Launcher too, with its leaderboards |
| 🐞 | **Debug mode** | Infinite lives, frozen time, god mode, level select, weapon change, save states (10 slots per version) and a free camera, just for fun |
| ⏺️ | **Game recording** | A game in a few KB, to watch again exactly as played: rewind, fast forward, frame stepping, jump to a time and take control |
| 🎬 | **Export to video** | Any recording to a 1080p MP4 with sound, with or without filters (needs ffmpeg) |
| 📸 | **Screenshots** | Shift+F12 saves a PNG at the board's own resolution |
| ⏳ | **Loading screen** | During the board's memory test, with your own background image if you like |
| ⚙️ | **Engine without the game** | Leave your ROMs (zip or 7z) in a folder and open it: no compiler or tools to install |
| 📦 | **Installer** | Puts the game in the applications menu (Linux) or the Start menu (Windows), with its own icon |
| 🌍 | **Languages** | English, Spanish and Russian; more can be added with a text file |

<a id="getting-started"></a>
## 🚀 Getting started

You need a computer with **Linux** (tested on Arch/EndeavourOS, Debian, Ubuntu and Fedora) or
**Windows** (with MSYS2). It should also work on **macOS**, but it has not been tried yet.

1. **Install the dependencies:** a C compiler, `make`, Python 3 with NumPy and Pillow, and SDL2.
   One command per distribution.
2. **Copy your ROMs** into `roms/`. At least **`gngb.zip`**; the other versions are optional.
3. **Build** with `make -j$(nproc)`. It takes from half a minute to a few minutes.
4. **Play** with `./build/gng`, or install it with `./instalar.sh` to have it in your applications
   menu. Once installed, neither the ROMs nor the project folder are needed.

> [!TIP]
> **The easy way, without building anything:** on Windows, or on Linux x64 or ARM64 (a handheld console,
> for example), download the [engine package](docs/INSTALL.md#engine-package), leave your ROM in its
> `roms` folder and open it. It also works with [Recomp Launcher](docs/INSTALL.md#recomp-launcher).

The exact commands for each system are in the [installation guide](docs/INSTALL.md), and the ROMs
for each version in the [ROMs guide](roms/README.md).

<a id="philosophy"></a>
## 🧭 Philosophy

1. **Faithfulness first.** The game logic is the original 6809 program, not a reimplementation.
   Nothing in the gameplay is "improved": if the arcade machine did it, so does the port.
2. **Extras are optional and stay outside the game.** 16:9, stereo or CRT effects are added
   *around* the original code. With the default settings you get the arcade machine as it was.
   The only exception is optional too: the PLAYABLE margins of 16:9 change the game a little, so that what
   is at the sides can be seen coming and walked on. The manual
   [says what changes](docs/MANUAL.md#margins-playable).
3. **Nothing from the game in the repository.** Only the tools and the port's own code are
   published. Everyone builds the game from their own ROMs. The only compiled program that is
   distributed is the engine, because it has nothing of the game inside.
4. **Easy for everyone.** Four packages, a few commands to copy and paste, and an installer.

<a id="documentation"></a>
## 📚 Documentation

| Document | Contents |
|---|---|
| 🚀 [Installation guide](docs/INSTALL.md) | Dependencies, ROMs, building, installing and common problems |
| 🎮 [User manual](docs/MANUAL.md) | Controls, menu, video, recordings, high scores, achievements and debug mode |
| 💾 [ROMs guide](roms/README.md) | The 14 versions: what changes in each and some curiosities |
| 🛠️ [Development](docs/DEVELOPMENT.md) | How it is made: recompiler, verification against MAME, tools, code |
| 🔌 [Hardware notes](docs/HARDWARE.md) | The board, memory maps, RAM variables, DIP switches and level maps |
| 📜 [Changelog](CHANGELOG.md) | What is new in each version |

<a id="license"></a>
## ⚖️ License and copyright

The **code of this project** is free software under the **GNU General Public License, version 3 or
later** (see [`LICENSE`](LICENSE)).

| Code by others, in the engine | License |
|---|---|
| [TinyCC](https://github.com/TinyCC/tinycc) (downloaded when building) | LGPL 2.1 |
| [LZMA SDK](https://www.7-zip.org/sdk.html), by Igor Pavlov ([`third_party/lzma`](third_party/lzma/README.md)) | Public domain |
| [Recomp Achievements](https://github.com/elripalda/RecompAchievements), by Ripalda ([`third_party/recomp-achievements`](third_party/recomp-achievements/README.md)) | Its own, which allows using it in GPL games |
| [rcheevos](https://github.com/RetroAchievements/rcheevos) and [cJSON](https://github.com/DaveGamble/cJSON), inside it | MIT |

> [!CAUTION]
> *Ghosts'n Goblins* and *Makaimura* are trademarks of **Capcom**. The game's program, graphics,
> music and sound belong to their owners, **are not part of this repository** and are not covered
> by its license. What you build from your ROMs contains the game itself: it is for your personal
> use and must not be shared.

This project builds on the work of the [MAME](https://www.mamedev.org/) developers, whose `gng`
driver is the reference for the hardware and the list of versions, and whose emulator has been used
to verify the port.
