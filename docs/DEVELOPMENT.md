# Development documentation

**[Leer en castellano](DEVELOPMENT.es.md)** · [Back to the README](../README.md)

How gng-recomp is built and verified. For the board itself (memory maps, RAM
variables, DIP switches, level map format) see the [hardware notes](HARDWARE.md).

- [Principles](#principles)
- [Source layout](#source-layout)
- [Build pipeline](#build-pipeline)
- [The recompiler](#the-recompiler)
- [The runtime](#the-runtime)
- [The frontend](#the-frontend)
- [Verification against MAME](#verification-against-mame)
- [The headless build](#the-headless-build)
- [Adding a version](#adding-a-version)
- [Languages](#languages)
- [Testing on other distributions](#testing-on-other-distributions)
- [Project history](#project-history)

## Principles

- **The repository contains no ROMs and nothing derived from them.** Every
  generated file (C code, graphics, data) goes to `build/` or `out/`, both
  ignored by git. Each user generates them from their own ROMs.
- **The game logic is the original program.** The port re-implements the
  hardware (video, sound, inputs) and recompiles the 6809 code; it never
  re-implements the game. Extras hook in from the outside.
- **Every change is checked against MAME.** The reference is the `gngb` set in
  MAME 0.289; the headless build must produce the same RAM, frame by frame.

## Source layout

```
gng-recomp/
├── roms/          your zip files (ignored by git)
├── tools/         Python: ROM identification, recompiler, graphics, comparisons
├── mame/          Lua scripts that extract traces, RAM and audio from MAME
├── src/           the port in C
├── lang/          translations (en.txt); Spanish is built in (src/lang_es.def)
├── tests/         recorded input scripts (a test game, sound commands)
├── docs/          documentation
├── build/         generated code, data and executables (ignored by git)
└── out/           traces, captures, comparisons (ignored by git)
```

| Tool | Purpose |
|---|---|
| `tools/build_versions.py` | Called by `make`: finds the versions present in `roms/`, extracts their data and runs the recompiler |
| `tools/versions.py` | The 14 versions: chips (by CRC), RAM code address, recompiler hooks, flags |
| `tools/recomp.py` | 6809 → C static recompiler |
| `tools/m6809.py`, `tools/dis_main.py` | 6809 decoder and disassembler |
| `tools/gng_rom.py` | ROM identification and loading (by CRC, split sets) |
| `tools/extract_gfx.py` | Decodes characters, tiles and sprites |
| `tools/find_version_data.py` | Locates the data a new version needs (RAM code, hook addresses) |
| `tools/render_frame.py`, `tools/film.py` | Render a captured frame / an animated GIF |
| `tools/compare_ram_frames.py`, `compare_audio.py`, `compare_ciclos.py` | Comparisons against MAME |
| `tools/check_decoder.py`, `check_trace.py`, `trace_mame.sh` | Decoder and coverage checks against MAME traces |
| `tools/check_lang.py` | Checks translations (missing keys, format strings, text length) |
| `tools/probar_distros.sh`, `prueba_compilacion.sh` | Build tests on other distributions |

## Build pipeline

```
make
 └─ build/versions.mk ← tools/build_versions.py roms [out/trace_unique.log]
      ├─ for each version found in roms/ (chips identified by CRC):
      │    build/data/<version>/maincpu.bin, audiocpu.bin, gfx.bin
      ├─ for each distinct 6809 program:
      │    build/code_<program>/<program>_code_00..15.c + _dispatch.c
      └─ build/versions.c (version table) and build/versions.mk (object list)
 └─ build/gng           SDL2 frontend
 └─ build/gng_headless  no window, for tests
```

- Versions that share a program share the generated code (14 versions, 10
  programs).
- The script only rewrites files whose content changes, so `make` recompiles
  only what is needed.
- Generated C is compiled with `-O0`: it compiles much faster and the game
  still runs hundreds of times faster than needed.
- A MAME execution trace (`out/trace_unique.log`) is optional. The recompiler
  covers the whole ROM without it; a fresh clone builds identical code.

## The recompiler

`tools/recomp.py` translates the main 6809 program into C.

- **Full coverage:** besides the code reached from the entry points, every
  byte of the ROM that could start a valid instruction is translated, so any
  jump target exists in C. Indirect jumps go through a dispatch table
  (`_dispatch.c`).
- **Exact semantics:** registers and the ALU are in `src/cpu.h`, with exact
  flags (half carry, overflow, DAA...). Each instruction adds its cycle count,
  so interrupts and slowdowns happen exactly when they did on the board.
- **Banked ROM:** the 4000-5FFF window has 5 pages; each page is translated
  separately and the bank register selects which code runs.
- **Code in RAM:** at start-up the game copies a ROM checksum routine to RAM
  and runs it there. That routine is recompiled from its ROM source and mapped
  to its RAM address (`ram_code` in `tools/versions.py`).
- **Code split** into 16 files so they compile in parallel.
- **Hooks:** a version can ask for `gng_hook(id)` to be called at a given
  address (`hooks` in `tools/versions.py`, implemented in `src/debug.c`). A
  hook can read and change registers and decide whether the original
  instruction runs:

| Id | Name | Use |
|---|---|---|
| 1 | `HOOK_GOD_ENEMY` | God mode: skip the Arthur–enemy collision routine |
| 2 | `HOOK_GOD_SHOT` | God mode: skip the Arthur–enemy shot collision routine |
| 3 | `HOOK_WIDE_VISIBLE` | 16:9: treat objects up to 43 px beyond each edge as visible (routine 8e41). That flag is also used by collisions and enemy logic, so this mode can play slightly differently from the board. Drawing them without telling the game was tried in 2026.12.08-5: the game does not animate or move what is off screen, so they looked frozen and flickering |

## The runtime

| File | Contents |
|---|---|
| `src/runtime.c` | The board: memory map, banking, inputs, DIP switches, sprite buffer, one IRQ per frame |
| `src/video.c` | Characters, tiles and sprites with priorities and palette; 16:9 margins from the level map |
| `src/sound.c`, `src/z80.c`, `src/ym2203.c` | Sound board: Z80 interpreter and two YM2203 (FM + SSG) written from scratch, stereo mix and resampling |
| `src/version.c` | Version table, loading of each version's data |
| `src/transfer.c` | Version switch mid-game: boots the other version at full speed in the background and restores the game state |
| `src/debug.c` | Debug mode (panel, cheats, level select, save states) and hooks |
| `src/gamevars.h` | Names for the game's RAM variables |
| `src/platform.c` | The few things that differ between Linux and Windows: folders, file listing, threads (no SDL, so the headless build uses it too) |

**16:9.** The game only draws each new background column just before it
scrolls in, so the right margin is read from the level map in the ROM (256×256
blocks, 32×32 metatiles, 16×16 tiles; format in [HARDWARE.md](HARDWARE.md#level-map)).
Each frame the decoded map is checked against video RAM, tolerating animated
tiles; if they do not match, the margins stay black. Sprites in the margins
come from the 9-bit sprite X. Hook 3 makes the game keep objects visible a
little further out. `ampliado_como_la_placa = 1` disables the hook.

## The frontend

| File | Contents |
|---|---|
| `src/main_sdl.c` | Window, main loop, port keys, presentation |
| `src/input.c` | Controls for two players (keyboard and up to two gamepads), remapping, coin/start pulses (4 frames pressed, 3 released, as the coin routine expects), routing to the board ports: upright → everything to P1 (turns); cocktail (`dsw2 & 0x04`) → player 2 to its own port. Each key is bound to one action only |
| `src/menu.c`, `src/config.c` | Configuration menu and `~/.config/gng-recomp/gng.cfg` |
| `src/lang.c` | Translations |
| `src/scores.c` | High-score history (see below) |
| `src/loading.c`, `src/png.c` | Loading screen; optional PNG background read by a small built-in decoder (own inflate, no dependencies) |
| `src/crt.c` | CRT effect on the CPU (see below) |
| `src/port_version.h` | Port version and release notes, printed at start-up |

**High scores.** The game's own BEST RANKING table is never touched. At game
over, sub-state `$05` goes through 2 (new entry in the game's table), 3
(initials entry) and 4 (continue screen). When it reaches 4 the initials are
final, so the current player's score (`$68`) is recorded there, even if the
player then quits or resets during the countdown. When the game leaves game
mode (`$02` leaves 2), anything not yet recorded is added, such as the waiting
player in a two-player game (their block is at +0x3E0). If it makes the version's top 10 it is appended to
`puntuaciones.txt` with the initials of the new entry in the game's table (or
the last initials used). Each line ends with a SipHash-2-4 signature (fixed key
in `scores.c`); lines that do not verify are ignored.

**CRT.** `crt.c` builds the picture at the exact size of the game area (the
same as without effects, up to 1344 lines; beyond that the GPU scales it) from
the board's image: each line is a Gaussian beam whose width depends on its
brightness, sharpened horizontal interpolation, glow (5×3 blur in linear
light), slot mask, and barrel curvature with rounded corners. Everything fixed
(source of each pixel, mask, vignette) goes into tables rebuilt only when the
size or settings change; each frame is split across up to 8 threads.

**Installation.** `instalar.sh` copies the executable, the data of the
versions in `build/versions.c` and the translations, adds a desktop entry and
an icon (`tools/gng-recomp.svg`), and writes `desinstalar.sh`. The game looks
for its data in `$GNG_DATA`, `$XDG_DATA_HOME/gng-recomp/data`,
`~/.local/share/gng-recomp/data`, `<exe>/../share/gng-recomp/data` and
`<exe>/data`.

## Verification against MAME

The Lua scripts in `mame/` play the same recorded game in MAME
(`tests/partida.txt`: coin, start and joystick inputs on fixed frames) and dump
what is needed for comparison.

**RAM, frame by frame** (the main test):

```bash
mame gngb -rompath roms -plugins -noplugin data -nothrottle -sound none \
     -seconds_to_run 25 -autoboot_script mame/ram_frames.lua      # → out/ram_mame.bin
./build/gng_headless --ramframes 1289 1309 out/ram_port.bin tests/partida.txt
python3 tools/compare_ram_frames.py out/ram_mame.bin out/ram_port.bin
```

Every frame must read "igual" (identical). This test runs before every
release.

**Video:** `mame/dump_frame.lua` captures frames in MAME; `tools/render_frame.py`
renders the same memory with the port's video code; both images must match
pixel by pixel (moving sprites aside, which are buffered one frame).

**Audio:**

```bash
mame gngb -rompath roms -plugins -noplugin data -nothrottle \
     -wavwrite out/mame_partida.wav -seconds_to_run 38 -autoboot_script mame/partida.lua
./build/gng_headless --wav 2200 out/partida.wav tests/partida.txt
python3 tools/compare_audio.py out/mame_partida.wav out/partida.wav out/comparacion.png
```

`mame/sonidos.lua` with `tests/sonidos_*.txt` injects sound commands during the
start-up RAM test, to compare the sound board on its own.

**Decoder and cycles:** `tools/trace_mame.sh` records the instructions MAME
executes; `tools/check_trace.py` and `tools/check_decoder.py` compare our
decoder with them, and `mame/ciclos.lua` + `tools/compare_ciclos.py` compare
cycle counts.

## The headless build

`build/gng_headless` runs the game without a window or sound device.

| Option | Use |
|---|---|
| `--ramframes A B file` | Dump the RAM between two frames (compare with MAME) |
| `--anchoppm A B dir [script]` | Save the 16:9 image (PPM) of each frame between A and B |
| (player) | While playing, `src/replay.c` keeps a full snapshot every `PLAY_KEY` (60) frames; `play_seek` goes to any frame, rebuilding a 60-frame stretch from its snapshot to step backwards. Seeking gives the same RAM as playing straight through |
| (info block and export) | `GNGINP02` recordings carry, after the 56-byte header, a 512-byte `key=value` text block (date, filters at the start and, when it ends, `frames`, `trucos`, `procesador_rapido`, `nivel_max`, `puntos`); `GNGINP01` files, without it, are still read. `src/export.c` (no SDL) exports in two passes: first the sound to a temporary WAV, then raw frames to ffmpeg through a pipe (`libx264 -preset veryfast -crf 22`, AAC; `GNG_X264` replaces the video options, e.g. `GNG_X264="-c:v libx264 -preset slow -crf 20"`); without ffmpeg, PNG + WAV |
| `--exportar RECORDING OUTPUT [--sin-filtros]` | Export to video without a window. Without an info block the filters come from `GNG_EXPORT_LOOK="16:9,aspect43,scanlines,crt,curve"`; `GNG_REC_META` sets the info block of test recordings |
| `--grabar FILE` / `--reproducir FILE` | Record the run to a `.gnginp` file / play one back (any mode; frames keep the recording's numbering). With `GNG_RECF=N`, prints which board frame is the recording's frame N (the **F** counter on screen) |
| `--film frames step dir` | Save frames for `tools/film.py` |
| `--wav frames file` | Record the audio (`--salida 1` stereo, `--hq` high quality) |
| `--latch file` | Inject sound commands instead of playing |
| `--version id` | Choose the version (e.g. `makaimurg`) |
| `--nivel n`, `--arma n`, `--dios` | Debug mode: starting level, weapon, god mode |
| `--dsw XXYY` | DIP switches in hex: DSW1 = XX, DSW2 = YY |
| `--ciclos frames file`, `--render capture png` | Per-frame CPU state for `tools/compare_ciclos.py`; render a capture with the port's video code |

A script file (such as `tests/partida.txt`) can be given as the last argument
to replay recorded inputs.

## Adding a version

1. Check which chips differ from gngb (CRC, similarity).
2. `python3 tools/find_version_data.py gg4 gg3 gg5` finds `ram_code` and the
   hook addresses. Without code in RAM: `ram_code="ninguno"`.
3. Add the entry to `tools/versions.py` and its names to `lang/*.txt`; `make`
   only compiles what is new.

## Languages

- Spanish is built into the program (`src/lang_es.def`) and is the fallback:
  anything missing in a translation is shown in Spanish.
- Other languages are text files in `lang/` with `KEY = TEXT` lines. Copying
  `en.txt` as, say, `fr.txt` and translating it adds a language without
  recompiling.
- `python3 tools/check_lang.py` reports missing or extra keys, mismatched
  `%d`/`%s` and texts that do not fit on screen.
- The ROM font only has capitals, digits and a few symbols. Accents, the
  diaeresis, Ñ and Ç are drawn over (or under) the ROM letter; ¿ and ¡ are ?
  and ! rotated; the down arrow is the ROM's up arrow rotated.
- Cyrillic (`src/cyr_font.h`, used by `lang/ru.txt`): letters that look like a
  Latin one (А, В, Е, К, М...) use that ROM letter; И and Я are the ROM's N and
  R mirrored; the rest are drawn by the port in the same 2-pixel style. There
  are also versions for the port's own font and for the small panel font.

## Windows

- `src/platform.c` holds everything that differs (folders, file listing,
  threads); the rest is portable C and SDL2.
- **On Windows**, with MSYS2 (MINGW64 terminal), `make` builds `build/gng.exe`,
  embeds the icon (`src/gng.rc`, `tools/gng-recomp.ico`) and copies `SDL2.dll`.
- **From Linux**, with mingw-w64 (`sudo pacman -S mingw-w64-gcc wine`) and the
  `SDL2-devel-2.x-mingw` package from SDL's releases:
  `make win SDL2_MINGW=/path/x86_64-w64-mingw32` builds `build/win/gng.exe`
  (objects in `build/win/`, so they do not mix with the Linux build) and copies
  `SDL2.dll`. Test it from the project root with `wine build/win/gng.exe`.
  `CONSOLE=1` keeps the console window to see the messages.
- `instalar.bat` / `instalar.ps1` install per user (no administrator rights)
  in `%LOCALAPPDATA%\Programs\gng-recomp`, with Start menu shortcuts and an
  entry in Installed apps (`HKCU\...\Uninstall\gng-recomp`).

## Testing on other distributions

`tools/probar_distros.sh [debian ubuntu fedora arch]` starts a disposable
container per distribution (podman or docker), installs only the packages
listed in the installation guide and runs `tools/prueba_compilacion.sh` inside.
That script builds from a clean copy (like a `git clone`: no `build/`, `out/`
or ROMs in the tree), checks there are no compiler warnings, runs the RAM test
against MAME (if `out/ram_mame.bin` exists) and tests `instalar.sh` and
`desinstalar.sh`. The project is mounted read-only. Logs go to
`out/distros/<distro>.log`.

`tools/prueba_compilacion.sh` also works on its own, to check that a fresh
clone builds on your machine.

## Project history

| Phase | Result |
|---|---|
| 0-1 | ROM identification, graphics extraction, palette from MAME, renderer validated pixel by pixel |
| 2 | 6809 decoder and disassembler, checked against MAME traces |
| 3 | Recompiler with full ROM coverage; the game runs |
| 4 | Sound board (Z80 + 2 × YM2203), calibrated against MAME |
| 5 | Debug mode, configuration menu |
| 6 | 14 versions in one executable |
| 7 | Cycle-exact 6809: RAM identical to MAME frame by frame |
| 8-11 | Version switch mid-game, loading screen, stereo, languages |
| 12 | 16:9 mode |
| 13-16 | Controls, high scores, installer, CRT effects |
