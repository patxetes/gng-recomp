<div align="center">

# 📜 Changelog

**What is new in each published version, newest first**

<sub>[🏠 README](README.md) · [🚀 Installation](docs/INSTALL.md) · [🎮 Manual](docs/MANUAL.md) · [💾 ROMs](roms/README.md) · [🛠️ Development](docs/DEVELOPMENT.md) · [🔌 Hardware](docs/HARDWARE.md) · **📜 Changelog** · [Leer en castellano](CHANGELOG.es.md)</sub>

</div>

The number of each version is its date and its place in that day: 2026.12.28-4 is the fourth one of 28 December
2026. Some numbers are missing because not all of them are published. The packages are on the
[releases page](https://github.com/patxetes/gng-recomp/releases).

## [2026.12.28-4](https://github.com/patxetes/gng-recomp/releases/tag/v2026.12.28-4) · 2026-12-28

- 🏅 **Achievements:** 22, each named after a song, with a notice on the screen and their own page in the menu ([manual](docs/MANUAL.md#achievements)).
- 🏅 **Records:** two tables with your ten best scores and your ten fastest times in level 1.
- They work in Recomp Launcher too, which shows them itself.

## [2026.12.28-3](https://github.com/patxetes/gng-recomp/releases/tag/v2026.12.28-3) · 2026-12-28

- 🖥️ **16:9 rebuilt:** stage edges, camera and ground of the margins. **MARGINS** is now BOARD (the exact arcade game) or PLAYABLE (enemies can be seen coming and Arthur gets closer to the edges); it replaces A and B ([what changes](docs/MANUAL.md#margins-playable)).
- 🐛 Exporting a video no longer leaves the cheats of that recording turned on.
- 🐛 Changing version ends the recording in progress.
- 📦 Clearer setup steps in Recomp Launcher, and how to install the game from its catalog.

## [2026.12.22-4](https://github.com/patxetes/gng-recomp/releases/tag/v2026.12.22-4) · 2026-12-22

- 🖥️ VSync is no longer experimental.

## [2026.12.22-3](https://github.com/patxetes/gng-recomp/releases/tag/v2026.12.22-3) · 2026-12-22

Pre-release.

- 📦 Packages ready to use for Linux x64 and Windows x64, besides ARM64.
- 📦 The engine works with [Recomp Launcher](https://recomplauncher.com): setup, settings and saves.
- 💾 ROMs can be in 7z as well as in zip. If a file cannot be used, the message says why.
- 🐛 A partial ROM set added later finds the chips of its parent.

## [2026.12.21-4](https://github.com/patxetes/gng-recomp/releases/tag/v2026.12.21-4) · 2026-12-21

Pre-release, for Linux ARM64.

- ⚙️ **Engine without the game:** a program with nothing of the game inside, which builds it from your own ROMs the first time you open it. It carries a small C compiler (TinyCC), so nothing else has to be installed.
- ☰ **ABOUT** page in the menu: version, kind of build and website.
- 🌍 English is now the base language. The first time, the menu uses the system's language.
- 🐛 The engine also runs on systems with SELinux.

## [2026.12.16-11](https://github.com/patxetes/gng-recomp/releases/tag/v2026.12.16-11) · 2026-12-16

- 🖥️ **16:9: choose how the margins behave.** BOARD is the exact arcade game, in A enemies are seen coming, and B has fewer glitches. (Since 2026.12.28-3 they are BOARD and PLAYABLE.)
- 🖥️ In A and B the camera can go back one margin width, to reach the ladders seen at the left.
- 🐞 **FREE CAMERA** in the debug mode, just for fun.
- 🐛 Birds in stage 2 no longer jump in height when they appear in the margins.
- 🐛 Black bands on the windows of stage 2.

## [2026.12.15-1](https://github.com/patxetes/gng-recomp/releases/tag/v2026.12.15-1) · 2026-12-15

- 📁 **Portable mode:** with an empty `portable.txt` next to the program, everything is kept in that folder.
- ☰ The left stick also moves through the menus, LOAD is back in STATES AND RECORDINGS, and CONTROLS shows real arrows.
- 📸 F12 also works with the menu open, and saves it too.
- ✅ `gng --grabar` records from power-on, to compare a whole game with MAME.
- 📚 All the documentation rewritten, in English and Spanish.

## [2026.12.09-8](https://github.com/patxetes/gng-recomp/releases/tag/v2026.12.09-8) · 2026-12-09

- 💾 **Save states:** 10 slots for each version (F6 / Shift+F6 to change).
- ☰ New **STATES AND RECORDINGS** menu.
- ⏺️ **Recording player:** rewind and fast forward up to x8, pause, frame by frame, jump to a time and take control.
- ⏺️ Each recording keeps its date, filters and a summary of the game.
- 🎬 **Export to video:** 1080p MP4 with sound, with or without filters (needs ffmpeg).
- 🐛 In 16:9, wrong graphics in the margins after rewinding.

## [2026.12.08-4](https://github.com/patxetes/gng-recomp/releases/tag/v2026.12.08-4) · 2026-12-08

- 📸 **Screenshots** with F12, at the board's resolution.
- ⏺️ **Game recordings:** F9 records and F10 plays the last one. They keep the inputs, not a video, so they are the exact same game in a few KB.
- 🎮 **QUICK START** (off by default): Start inserts the coin when there are no credits.
- 🎮 The debug actions can go on any free button of the gamepad.
- 🔤 Thinner menu font, and full labels on the DEBUG page.
- 🐛 The button held when closing the menu no longer reaches the game.
- 🐛 In 16:9, the margins dropped to 4:3 at some exact spots.

## [2026.12.06-7](https://github.com/patxetes/gng-recomp/releases/tag/v2026.12.06-7) · 2026-12-06

- 🖥️ **VSync**, experimental: the picture follows the monitor and the game follows its sound.
- 🐛 In 16:9, the right margin showed the wrong scenery when starting a game.

## [2026.12.06-5](https://github.com/patxetes/gng-recomp/releases/tag/v2026.12.06-5) · 2026-12-06

- 🎮 **Everything from the gamepad:** Select+Start opens the menu, the shoulder buttons and triggers handle the cheats of the debug mode, and the menu has a DEBUG page.
- ⌨️ Esc asks before quitting.
- 🐛 Fixes in 16:9.

## 2026.12.05-13 · 2026-12-05

- 🪟 **Windows:** building with MSYS2, installer and icon.
- 🌍 **Russian** menus, with Cyrillic letters.
- 🍎 **macOS:** building guide, not tried on a Mac yet.

## [2026.12.03-1](https://github.com/patxetes/gng-recomp/releases/tag/v1.0) · 2026-12-03

First public version, for Linux: the game recompiled from its 6809 code, with the same RAM as MAME frame by frame.

- 🕹️ 14 versions in one program, with a switch between them in the middle of a game.
- 🖥️ 16:9 mode and CRT effects.
- 🎧 Stereo sound.
- 🎮 Configurable controls, high-score history, debug mode and installer.

---

<div align="center">
<sub>[🏠 README](README.md) · [🚀 Installation](docs/INSTALL.md) · [🎮 Manual](docs/MANUAL.md) · [💾 ROMs](roms/README.md) · [🛠️ Development](docs/DEVELOPMENT.md) · [🔌 Hardware](docs/HARDWARE.md) · **📜 Changelog**</sub>
</div>
