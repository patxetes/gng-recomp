<div align="center">

# 🛠️ Development documentation

**How gng-recomp is built and how it is checked against MAME**

<sub>[🏠 README](../README.md) · [🚀 Installation](INSTALL.md) · [🎮 Manual](MANUAL.md) · [💾 ROMs](../roms/README.md) · **🛠️ Development** · [🔌 Hardware](HARDWARE.md) · [Leer en castellano](DEVELOPMENT.es.md)</sub>

</div>

> [!NOTE]
> **You don't need any of this to play.** This is the internal documentation: how the game is
> recompiled, how the code is organised and how it is verified. For the board itself (memory maps,
> RAM variables, DIP switches, level map format) see the [hardware notes](HARDWARE.md).

- [🧭 Principles](#principles)
- [🗂️ Source layout](#source-layout)
- [🏗️ Build pipeline](#build-pipeline)
- [🔁 The recompiler](#the-recompiler)
- [🧩 The runtime](#the-runtime)
- [🖥️ The frontend](#the-frontend)
- [✅ Verification against MAME](#verification-against-mame)
- [🤖 The headless build](#the-headless-build)
- [➕ Adding a version](#adding-a-version)
- [🌍 Languages](#languages)
- [🪟 Windows](#windows)
- [🐧 Testing on other distributions](#testing-on-other-distributions)
- [📜 Project history](#project-history)

<a id="principles"></a>
## 🧭 Principles

| Principle | What it means in practice |
|---|---|
| 🚫 **Nothing from the ROMs in the repository** | Every generated file (C code, graphics, data) goes to `build/` or `out/`, both ignored by git. Everyone generates them from their own ROMs |
| 🎯 **The game logic is the original program** | The port re-implements the hardware (video, sound, inputs) and recompiles the 6809 code; it never re-implements the game. Extras hook in from the outside |
| ✅ **Everything is checked against MAME** | The reference is the `gngb` set in MAME 0.289; the headless build must produce the same RAM, frame by frame |
| 💬 **Code comments in English** | New code is commented in English. Older files still have comments in Spanish |

<a id="source-layout"></a>
## 🗂️ Source layout

| Folder | Contents |
|---|---|
| `roms/` | Your zip files (ignored by git) |
| `tools/` | Python: ROM identification, recompiler, graphics, comparisons |
| `mame/` | Lua scripts that extract traces, RAM and audio from MAME |
| `src/` | The port in C |
| `src/engine/` | The [engine without the game](#engine) |
| `src/prepare/` | ROM identification, recompiler and graphics, in C (see [Build pipeline](#build-pipeline)) |
| `packaging/` | What goes in the engine packages: `pack.sh`, `recomplauncher.json`, texts and licenses |
| `third_party/lzma/` | 7z decoder from the [LZMA SDK](https://www.7-zip.org/sdk.html), unchanged (public domain) |
| `third_party/recomp-achievements/` | Library that tells [Recomp Launcher](#achievements) about achievements, unchanged |
| `lang/` | Translations (`es.txt`, `ru.txt`); English is built in (`src/lang_en.def`) |
| `tests/` | Recorded input scripts (a test game, sound commands) the engine test without ROMs, and the achievements tests |
| `docs/` | Documentation |
| `build/` | Generated code, data and executables (ignored by git) |
| `out/` | Traces, captures, comparisons (ignored by git) |

| Tool | Purpose |
|---|---|
| `tools/build_versions.py` | Called by `make`: finds the versions present in `roms/`, extracts their data and runs the recompiler |
| `tools/versions.py` | The 14 versions: chips (by CRC), RAM code address, recompiler hooks, flags |
| `tools/recomp.py` | 6809 → C static recompiler |
| `tools/check_prepare.py` | Checks that `src/prepare/` and the Python tools give the same result (`make check-prepare`) |
| `tools/m6809.py`, `tools/dis_main.py` | 6809 decoder and disassembler |
| `tools/gng_rom.py` | ROM identification and loading (by CRC, split sets) |
| `tools/extract_gfx.py` | Decodes characters, tiles and sprites |
| `tools/find_version_data.py` | Locates the data a new version needs (RAM code, hook addresses) |
| `tools/render_frame.py`, `tools/film.py` | Render a captured frame / an animated GIF |
| `tools/compare_ram_frames.py`, `compare_audio.py`, `compare_ciclos.py` | Comparisons against MAME (`compare_ram_frames.py --resumen` for the long test) |
| `tools/check_decoder.py`, `check_trace.py`, `trace_mame.sh` | Decoder and coverage checks against MAME traces |
| `tools/check_launcher.py` | Checks `recomplauncher.json` against the port's settings |
| `tools/check_lang.py` | Checks translations (missing keys, format strings, text length) |
| `tools/probar_distros.sh`, `prueba_compilacion.sh` | Build tests on other distributions |

<a id="build-pipeline"></a>
## 🏗️ Build pipeline

```mermaid
flowchart TD
    M["make"] --> BV["tools/build_versions.py roms<br/>(+ optional out/trace_unique.log)"]
    BV -->|each version found| D["build/data/&lt;version&gt;/<br/>maincpu.bin, audiocpu.bin, gfx.bin"]
    BV -->|each distinct 6809 program| C["build/code_&lt;program&gt;/<br/>_code_00..15.c + _dispatch.c"]
    BV --> T["build/versions.c (table)<br/>build/versions.mk (objects)"]
    C --> G["build/gng<br/>SDL2 frontend"]
    C --> H["build/gng_headless<br/>no window, for tests"]
    T --> G
    T --> H
```

- Versions that share a program share the generated code (14 versions, 10 programs).
- The script only rewrites files whose content changes, so `make` recompiles only what is needed.
- Generated C is compiled with `-O0`: it compiles much faster and the game still runs dozens of times
  faster than needed (about 50 in a virtual machine with two cores).
- A MAME execution trace (`out/trace_unique.log`) is optional. The recompiler covers the whole ROM
  without it; a fresh clone builds identical code.
- The generated C also builds with [TinyCC](https://github.com/TinyCC/tinycc) (tested on Linux x86-64,
  and on arm64 under QEMU) and gives the same RAM. `make` still uses your system compiler.
- `src/prepare/` does the same job as `build_versions.py` in plain C, with no Python or other
  libraries: `make build/gng_prepare` and `./build/gng_prepare OUTDIR roms`. `make` still runs the
  Python tools.
- `src/prepare/` reads **zip** (`zip.c`, our own) and **7z** (`sevenzip.c`, with the LZMA SDK);
  `archive.c` tells them apart by their contents. The Python tools only read zip, because Python
  cannot open 7z without extra packages.

> [!IMPORTANT]
> The recompiler and the version table exist twice, in Python and in C. If you change one, change the
> other and run `make check-prepare`: it compares every generated file byte by byte.

<a id="engine"></a>
### ⚙️ The engine without the game

The normal executable has the translated game inside, so it cannot be shared. `make engine` builds
the same port with **nothing of the game in it**, using [TinyCC](https://github.com/TinyCC/tinycc) as
a library to compile the game code on the player's computer. GitHub Actions
[builds its packages](#automatic-packages) for Linux and Windows.

```bash
make engine                          # downloads TinyCC the first time (needs git)
./build/engine/gng --prepare roms    # only the first time: prepares your ROMs
./build/engine/gng
```

There are two ways to give it the ROMs:

- **The `roms` folder next to the program.** Leave your zip or 7z files there and open the game: it
  prepares whatever is new. If there is no game yet, it creates the folder and says so on the screen.
- **`gng --prepare`**, without a window and without asking anything. It is the one for launchers and
  scripts.

| `gng --prepare` | |
|---|---|
| `PATH...` | Zip or 7z files, or folders with them. With none, it only compiles what is already prepared |
| `--input=ID:PATH` | The same, with a name to say which file is wrong |
| `--data=DIR` | Where to leave the result. If not given: `$GNG_DATA`, `$RECOMPLAUNCHER_DATA/data`, the program's folder with `portable.txt`, or the folder that already has data |
| `--version=SET` | Version to compile (`gngb`, `makaimurg`...). If not given, the one in the settings |

It exits with 0 only if the game is ready, and then leaves `prepared.txt` in the data folder.

```mermaid
flowchart TD
    S["Version selected"] --> K{"Saved code<br/>up to date?"}
    K -->|yes| L["Load it"]
    K -->|no| R["Recompile maincpu.bin to C,<br/>in memory"]
    R --> T["Compile with TinyCC"]
    T --> F["Save in data/code/"]
    F --> L
    L --> P["Play"]
```

- The code of each version is compiled **once**, the first time it is used. It is compiled again only
  if an update changes the recompiler, `cpu.h`, `runtime.h` or the TinyCC revision.
- The ROMs are only needed to prepare the data; after that they can be deleted.
  Their chips are kept in `data/chips` (by CRC), so that a partial set added later finds its parent's.
- Each program takes about 46 MB on disk (68 MB on arm64).
- A saved file is used only if it is whole and its name has the right key (a checksum of all of the
  above and of the program itself). If it is not, it is made again.
- If the data folder cannot be written, the code is saved in the user's folder; if that cannot be
  written either, it is compiled just for that session.
- `src/engine/engine.c` has the version table and the saved code, and `src/engine/setup.c` the
  preparation. Everything else is shared with the normal build.

**Checked against the standard build:** the same RAM in all versions (12,000 frames of random play),
and the same RAM, picture and sound after 24 version switches in a row. Against MAME, the
[RAM test](#verification-against-mame) also passes on arm64 (QEMU) and Windows (Wine).

**Things to know when porting it:**

| System | Detail |
|---|---|
| 🐧 **Linux with SELinux** | Code cannot run from the heap, and TinyCC gets its memory with `malloc`. `engine_scan()` sets a fixed `M_MMAP_THRESHOLD` so that big blocks are always mapped apart |
| 🪟 **Windows** | The generated code can only reach the engine's variables if they are declared `__declspec(dllimport)`; `engine.c` adds it |
| 🍎 **macOS** | TinyCC supports it (Intel and Apple Silicon), but the engine has not been tried there |

**Cross-compiling, for example for arm64.** TinyCC is built as a single file with the settings in
`src/engine/tcc/config.h`, so its `configure` is not needed. `HOSTCC` is the compiler of your own
computer and `OBJ` a separate folder:

```bash
make OBJ=build/arm64 CC=aarch64-linux-gnu-gcc HOSTCC=gcc \
     SDL_CFLAGS="-I<SDL2 for arm64>/include/SDL2" SDL_LIBS="-L<SDL2 for arm64>/lib -lSDL2" \
     build/arm64/engine/gng
```

To make it run on older systems, compile against the libraries of an old distribution (the package
uses those of Ubuntu 22.04). In a package, SDL2 goes in `lib/`, with
`-Wl,-rpath,'$$ORIGIN/lib'` in `SDL_LIBS`.

**Building the packages by hand.** These are the scripts GitHub Actions uses. Each one downloads its SDL2
(version and checksums in `packaging/sdl2.sh`), builds the engine and leaves the package in
`build/packages/`:

```bash
packaging/build-linux.sh      # for this computer's processor; best inside Ubuntu 22.04
packaging/build-windows.sh    # from Linux, with mingw-w64
```

`packaging/pack.sh` is the last step on its own: it puts together the engine, SDL2, languages, licenses,
`portable.txt` and `recomplauncher.json`.

<a id="automatic-packages"></a>
### 📦 Automatic packages

`.github/workflows/packages.yml` builds the packages on GitHub:

```mermaid
flowchart TD
    P["Push to main"] --> C["Checks"]
    T["Push a tag, v2026.12.22-3"] --> C
    C --> L["Linux x64 and ARM64"]
    C --> W["Windows x64"]
    W --> R["Test on a real Windows"]
    L --> A["Packages in the run, under Artifacts"]
    R --> A
    A -->|only with a tag| D["Draft release"]
```

To publish a version:

1. Set `PORT_VERSION` and `PORT_NOTES` in `src/port_version.h`, add the version to
   [CHANGELOG.md](../CHANGELOG.md) and `CHANGELOG.es.md`, and push.
2. Push the tag, `v` and the same version. If they are different, the run stops.
3. A few minutes later there is a **draft** on the releases page, with the three packages and its
   notes, taken from `CHANGELOG.md`. Check it and publish it: nobody sees it until then. To see the
   notes before: `packaging/release-notes.sh`.

There are no ROMs on GitHub, so the engine is tested with `tests/engine_selftest.py`: a small 6809 program
of our own that the engine translates, compiles and runs, comparing the memory with the expected one. It
shows that the compiler works on each system. The [RAM test](#verification-against-mame) against MAME
still has to be done at home before the tag.

<a id="recomp-launcher"></a>
### 🕹️ Recomp Launcher

[Recomp Launcher](https://recomplauncher.com/sdk) reads `recomplauncher.json`
(`packaging/recomplauncher.json`), at the top of the package. It says which files to ask the player for,
how to prepare the game, what to back up and which settings to show.

| When the launcher starts it | What the engine does |
|---|---|
| `RECOMPLAUNCHER_DATA` | Everything is written there: settings, scores, states, recordings, game data. It wins over `portable.txt`. The `roms` folder is the one inside it |
| `RECOMPLAUNCHER` | `gng --prepare` writes `progress 0.5 text` and `wrong-input ID reason`, and leaves `gng.cfg` ready so that the launcher can show the settings |
| `RECOMPLAUNCHER_MODE=bigpicture` | Full screen, without changing the player's setting |

- The launcher prepares the game again after every update. The code already compiled is used if it is
  still good, and the version chosen in the menu stays unless the player gives a different ROM set.
- The settings are keys of `gng.cfg`, so adding or renaming one in `src/config.c` may mean changing
  the file too. `python3 tools/check_launcher.py` checks that both agree; with the
  [launcher's schema](https://github.com/elripalda/RecompLauncher/blob/main/docs/recomplauncher.schema.json)
  as an argument, the format too (needs the `jsonschema` package).
- Exit code 3 means that there is no game prepared; the launcher explains it to the player.
- To try it, unpack the package and add its folder (see [Installation](INSTALL.md#recomp-launcher)).
  With a verified developer account, **Settings > Developers > Add a build** also gives the game a
  **Developer** tab, which lists what the launcher finds in the file. Without one, that section is hidden.

<a id="the-recompiler"></a>
## 🔁 The recompiler

`tools/recomp.py` translates the main 6809 program into C (`src/prepare/recomp.c` is the same in C, for
the engine).

| Aspect | How it is handled |
|---|---|
| **Full coverage** | Besides the code reached from the entry points, every byte of the ROM that could start a valid instruction is translated, so any jump target exists in C. Indirect jumps go through a dispatch table (`_dispatch.c`) |
| **Exact semantics** | Registers and ALU in `src/cpu.h`, with exact flags (half carry, overflow, DAA...). Each instruction adds its cycle count, so interrupts and slowdowns happen exactly when they did on the board |
| **Banked ROM** | The 4000-5FFF window has 5 pages; each page is translated separately and the bank register selects which code runs |
| **Code in RAM** | At start-up the game copies a ROM checksum routine to RAM and runs it there. It is recompiled from its ROM source and mapped to its RAM address (`ram_code` in `tools/versions.py`) |
| **Splitting** | The code goes into 16 files so they compile in parallel |
| **Hooks** | A version can ask for `gng_hook(id)` to be called at a given address (`hooks` in `tools/versions.py`, implemented in `src/debug.c`). A hook can read and change registers and decide whether the original instruction runs |

| Id | Hook | Use |
|---|---|---|
| 1 | `HOOK_GOD_ENEMY` | God mode: skip the Arthur–enemy collision routine |
| 2 | `HOOK_GOD_SHOT` | God mode: skip the Arthur–enemy shot collision routine |
| 3 | `HOOK_WIDE_VISIBLE` | 16:9: treat objects up to 43 px beyond each edge as visible (routine 8e41). In stage 2, birds waiting to take off (they wait at a provisional height) keep the board's visibility; past the Big Men's house they already wait in their place and are seen coming in the margin |
| 8 | `HOOK_CAM_MIN` | 16:9 PLAYABLE: at the camera's left limit (`cmpd <$58`, in the routine that moves it left) the comparison is let through down to 43 px below the limit; in that strip the camera only follows how far Arthur walks, instead of jumping to put him at x = 128. It never goes below the limit there was when the section started (stage start or respawn): before that there are areas the game never expects to show, and the camera can wrap below 0. With the debug FREE CAMERA there is no limit at all (below 0 the camera wraps) |
| 9 | `HOOK_CAM_MOVE` | 16:9 PLAYABLE: right after the camera moves, sets the position hook 8 worked out, before the game checks whether a new background column comes in |
| 10 | `HOOK_EDGE` | 16:9 PLAYABLE: the three limits that stop Arthur 10 px from the edge of the 4:3 screen (`cmpd #$000A`, `#$0015` in gngc: walking right, walking left and in the air) move 33 px outwards, so he gets to 20 px from the edge of the picture. The game keeps no background there, so `video_edge_fill` (`src/video.c`) writes those columns into VRAM first; when it cannot, the board's limit stays |
| 11 | `HOOK_CAM_ARTHUR` | 16:9 PLAYABLE: with Arthur in the left margin, `Arthur's X - camera` is negative and the board (an unsigned comparison) would move the camera right; it is taken as 0 |

What the PLAYABLE margins do have changed over time, and each recording has to play back with the rules it was
played with. `wide_edges` (`src/debug.c`) says which ones; it is stored in every frame of the
recording, in bit 7 of byte 5 and in byte 9:

| `wide_edges` | In the recording | What it adds |
|---|---|---|
| 0 | Byte 5, bit 7 at 0 | As before: no hooks 10 and 11, no camera limit of each stage |
| 1 | Byte 5, bit 7 | Hooks 10 and 11, the camera limit of each stage and the stage 2 birds shown past the Big Men's house |
| 2 | Byte 9, bit 0 | Ground of the margins (`video_wide_fill`), edges of `edge_tile` and the 20 px in the castle too. Touches nothing in the first frame after a respawn, when the camera is still where Arthur died |
| 3 | Byte 9, bit 1 | No ground of the margins in the Big Men's house (stage 2, X 5184-5759): with it they walked out of it, into the air, a good deal more than on the board |
| 4 (now) | Byte 9, bit 2 | The two changes to the map of `video_map_fix`: no half bush of stage 1 at the start of stage 2, and two more tiles of floor in stage 6 (columns 490 and 491, row 159) |

> [!IMPORTANT]
> A change that alters the game in PLAYABLE needs a new `wide_edges` number. Otherwise, recordings made
> before it drift away. In 4:3 and BOARD nothing may change.

> [!WARNING]
> Hook 3's visible flag is also used by collisions and enemy logic, so wide 16:9 can play slightly
> differently from the board. Drawing those objects without telling the game was tried in
> 2026.12.08-5: the game does not animate or move what is off screen, so they looked frozen and
> flickering. It was dropped.

<a id="the-runtime"></a>
## 🧩 The runtime

| File | Contents |
|---|---|
| `src/runtime.c` | The board: memory map, banking, inputs, DIP switches, sprite buffer, one IRQ per frame |
| `src/video.c` | Characters, tiles and sprites with priorities and palette; 16:9 margins from the level map |
| `src/sound.c`, `src/z80.c`, `src/ym2203.c` | Sound board: Z80 interpreter and two YM2203 (FM + SSG) written from scratch, stereo mix and resampling |
| `src/version.c` | Version table, loading of each version's data |
| `src/transfer.c` | Version switch mid-game: boots the other version at full speed in the background and restores the game state |
| `src/debug.c` | Debug mode (panel, cheats, level select, save states) and hooks |
| `src/replay.c` | Game recordings (`.gnginp`): board snapshot, run-length coded inputs, info block, keyframes for seeking and rewinding |
| `src/export.c` | Export of a recording to video through ffmpeg (or PNG + WAV) |
| `src/png_write.c` | PNG writer for screenshots and exports (own deflate, no dependencies) |
| `src/achievements.c`, `src/ach_launcher.c` | [Achievements](#achievements) and records, and their link with Recomp Launcher |
| `src/gamevars.h` | Names for the game's RAM variables |
| `src/platform.c` | The few things that differ between Linux and Windows: folders, file listing, threads (no SDL, so the headless build uses it too) |

### 16:9

The game only draws each new background column just before it scrolls in, so the margins are read from
the level map in the ROM (256×256 blocks, 32×32 metatiles, 16×16 tiles; format in
[HARDWARE.md](HARDWARE.md#level-map)).

To **draw** the margins, in PLAYABLE and in BOARD:

1. Each frame the decoded map is checked against video RAM, tolerating animated tiles. If they do not
   match, the margins stay black.
2. Before the start or past the end of the stage (in the ROM comes another one) it goes on with its own
   pieces: `edge_tile`.
3. Sprites in the margins come from the 9-bit sprite X.

So that the game is also **played** there, in PLAYABLE only (`ampliado_como_la_placa = 0`):

1. Hook 3 makes the game keep objects visible a little further out.
2. `video_wide_fill` writes the columns of both margins into video RAM, so that the enemies there find
   the ground.
3. `video_edge_fill` does the same with the ones Arthur is about to step on near an edge, and hooks 10
   and 11 let him get there.
4. `video_map_fix` goes over the two places of the map that are different in PLAYABLE, at the end of each frame.

What is seen and what is walked on come from the same function, `edge_tile`, so that they never differ.
With the picture flipped, or in the prototype, nothing is written and the board's limits apply.

Mode B (`wide_fix`) is no longer in the menu. It wrote the ground, as PLAYABLE does now, and hid the enemies
that wait still; that second part stays only to play its recordings (byte 5, bit 5).

<a id="achievements"></a>
### Achievements

`src/achievements.c` compares the board's RAM with that of the previous frame, after each one
(`ach_frame`). It writes nothing in it, so the game is the same. The addresses are the same in every
version but the prototype, which has none.

| Piece | Where |
|---|---|
| List, detection, file, notice and menu page | `src/achievements.c` |
| Descriptions and other texts | `ACH_*` in `src/lang_en.def` and `lang/`. The titles are songs, the same in every language |
| Signature of each line, shared with the high scores | `src/sign.h` |
| Link with Recomp Launcher | `src/ach_launcher.c`, with the [Recomp Achievements](../third_party/recomp-achievements/README.md) library. `make RECOMP_ACH=0` leaves it out |
| List for the launcher's website | `tests/achievements_list.json`. The event names are the ones in `logros.txt`: never change them |

- **Test:** `make check-achievements` puts the board in each situation by writing its RAM, in each version
  you have, and then plays the part of the launcher (`tests/achievements_link.py`, only on Linux and macOS).
  `GNG_WIDE=1` does the same with the PLAYABLE margins.
- **In the launcher**, a cheat or a loaded state makes the rest of the session Casual, and bootlegs send
  nothing. While the launcher shows the achievements, our notice and page stay hidden.

### Recordings

```mermaid
flowchart LR
    H["Header<br/>56 bytes"] --> F["Info block<br/>512 bytes key=value"]
    F --> S["Board snapshot<br/>(state + cheats)"]
    S --> R["Frames<br/>10 bytes each, RLE"]
```

- **Header:** format (`GNGINP02`; `GNGINP01` files, without an info block, are still read) and
  game and port version.
- **Info block:** date, filters at the start and, when it ends, `frames`, `trucos`,
  `procesador_rapido`, `nivel_max` and `puntos`.
- **Snapshot:** the board, the cheats and what the 16:9 and the hooks remember between frames
  (`rec_state_save`). Older files only have the board and still play. If `wide_vars` or `mem`
  change, raise the number in `MEM_MAGIC` (`src/replay.c`).
- **Per frame:** inputs, DIP switches, cheats, fast CPU, objects in the margins, weapon and
  level.
- **Player:** keeps a full snapshot (16:9 memory included) every `PLAY_KEY` = 60 frames. `play_seek`
  goes to any frame by rebuilding a 60-frame stretch from its snapshot, so seeking or rewinding
  gives the same RAM as playing straight through.
- **Export** (`src/export.c`, no SDL): two passes. First the sound to a temporary WAV, then raw
  frames to ffmpeg through a pipe (`libx264 -preset veryfast -crf 22`, AAC). `GNG_X264` replaces
  the video options, e.g. `GNG_X264="-c:v libx264 -preset slow -crf 20"`. Without ffmpeg, PNG + WAV.

<a id="the-frontend"></a>
## 🖥️ The frontend

| File | Contents |
|---|---|
| `src/main_sdl.c` | Window, main loop, port keys, presentation |
| `src/input.c` | Controls for two players (keyboard and up to two gamepads), remapping, coin/start pulses (4 frames pressed, 3 released, as the coin routine expects), routing to the board ports: upright → everything to P1 (turns); cocktail (`dsw2 & 0x04`) → player 2 to its own port. Each key is bound to one action only |
| `src/menu.c`, `src/config.c` | Configuration menu and `gng.cfg` |
| `src/lang.c` | Translations |
| `src/scores.c` | High-score history (see below) |
| `src/loading.c`, `src/png.c` | Loading screen; optional PNG background read by a small built-in decoder (own inflate, no dependencies) |
| `src/crt.c` | CRT effect on the CPU (see below) |
| `src/port_version.h` | Port version and release notes, printed at start-up |

### High scores

The game's own BEST RANKING table is never touched. The port follows sub-state `$05` at game over:

```mermaid
flowchart LR
    A["2: new entry<br/>in the game's table"] --> B["3: initials"]
    B --> C["4: continue screen<br/>→ score recorded ($68)"]
    C --> D["$02 leaves 2<br/>→ anything missing is added"]
```

- When it reaches 4 the initials are final, so the current player's score is recorded there, even
  if the player then quits or resets during the countdown.
- When the game leaves game mode, anything not yet recorded is added, such as the waiting player in
  a two-player game (their block is at +0x3E0).
- If it makes the version's top 10 it is appended to `puntuaciones.txt` with the initials of the
  new entry in the game's table (or the last initials used).
- Each line ends with a SipHash-2-4 signature (fixed key in `scores.c`); lines that do not verify
  are ignored.

### CRT

`crt.c` builds the picture at the exact size of the game area (the same as without effects, up to
1344 lines; beyond that the GPU scales it) from the board's image:

- each line is a Gaussian beam whose width depends on its brightness;
- sharpened horizontal interpolation;
- glow (5×3 blur in linear light);
- slot mask and barrel curvature with rounded corners.

Everything fixed (source of each pixel, mask, vignette) goes into tables rebuilt only when the size
or settings change; each frame is split across up to 8 threads.

### Installation

`instalar.sh` copies the executable, the data of the versions in `build/versions.c` and the
translations, adds a desktop entry and an icon (`tools/gng-recomp.svg`), and writes
`desinstalar.sh`. The game looks for its data, in this order, in `$GNG_DATA`,
`$XDG_DATA_HOME/gng-recomp/data`, `~/.local/share/gng-recomp/data`,
`<exe>/../share/gng-recomp/data` and `<exe>/data`.

<a id="verification-against-mame"></a>
## ✅ Verification against MAME

The Lua scripts in `mame/` play the same game in MAME as the port does and dump what is needed for
the comparison.

```mermaid
flowchart LR
    I["Inputs<br/>(script or recording)"] --> M["MAME + Lua script"]
    I --> P["gng_headless"]
    M --> RM["MAME RAM<br/>per frame"]
    P --> RP["Port RAM<br/>per frame"]
    RM --> C{"compare_ram_frames.py"}
    RP --> C
    C -->|all equal| OK["✅ Identical"]
    C -->|difference| KO["First different frame<br/>and its addresses"]
```

### RAM, frame by frame (the main test)

It plays `tests/partida.txt` (coin, start and joystick on fixed frames) on both sides:

```bash
mame gngb -rompath roms -plugins -noplugin data -nothrottle -sound none \
     -seconds_to_run 25 -autoboot_script mame/ram_frames.lua      # → out/ram_mame.bin
./build/gng_headless --ramframes 1289 1309 out/ram_port.bin tests/partida.txt
python3 tools/compare_ram_frames.py out/ram_mame.bin out/ram_port.bin
```

> [!IMPORTANT]
> Every frame must read "igual" (identical). This test runs before every release.

### RAM over a whole game (the long test)

The short test only covers a few seconds of the first level. This one uses a real game, played by a
person and as long as you like:

```bash
./build/gng --grabar        # play from power-on; quit or F9 to stop
./build/gng_headless --prueba-larga ~/.config/gng-recomp/grabaciones/FILE.gnginp
mame gngb -rompath roms -plugins -noplugin data -nothrottle -sound none \
     -video none -autoboot_script mame/prueba_larga.lua             # → out/ram_mame_largo.bin
python3 tools/compare_ram_frames.py --resumen out/ram_mame_largo.bin out/ram_port_largo.bin
```

1. **`gng --grabar`** starts recording before the board's first frame. Play in 4:3 (or 16:9 with
   `ampliado_como_la_placa = 1`), with no cheats and no fast CPU.
2. **`--prueba-larga`** replays the recording and writes the inputs on every change to
   `out/entradas_largas.txt` (with the DIP switches in its header) and the port's RAM on every frame
   to `out/ram_port_largo.bin`. It stops at the first frame with cheats, fast CPU, 16:9 objects in
   the margins or changed DIP switches.
3. **`mame/prueba_larga.lua`** sets the same DIP switches, feeds the same inputs bit by bit and quits
   on its own at the end.
4. **The comparison** reads both files gradually and reports how many frames match and the first one
   that doesn't, with its addresses.

> [!NOTE]
> The RAM files take about 8 KB per frame: around 175 MB per 6 minutes of play.

### Video, audio, decoder and cycles

| What | How |
|---|---|
| **Video** | `mame/dump_frame.lua` captures frames in MAME; `tools/render_frame.py` renders the same memory with the port's video code. They must match pixel by pixel (moving sprites aside, which are buffered one frame) |
| **Audio** | See the commands below. `mame/sonidos.lua` with `tests/sonidos_*.txt` injects sound commands during the start-up RAM test, to compare the sound board on its own |
| **Decoder** | `tools/trace_mame.sh` records the instructions MAME executes; `tools/check_trace.py` and `tools/check_decoder.py` compare the port's decoder with them |
| **Cycles** | `mame/ciclos.lua` + `tools/compare_ciclos.py` |

```bash
mame gngb -rompath roms -plugins -noplugin data -nothrottle \
     -wavwrite out/mame_partida.wav -seconds_to_run 38 -autoboot_script mame/partida.lua
./build/gng_headless --wav 2200 out/partida.wav tests/partida.txt
python3 tools/compare_audio.py out/mame_partida.wav out/partida.wav out/comparacion.png
```

<a id="the-headless-build"></a>
## 🤖 The headless build

`build/gng_headless` runs the game without a window or sound device. A script file (such as
`tests/partida.txt`) can be given as the last argument to replay recorded inputs.

| Option | Use |
|---|---|
| `--ramframes A B file` | Dump the RAM between two frames (compare with MAME) |
| `--prueba-larga RECORDING` | Prepare the long test against MAME (see above) |
| `--anchoppm A B dir [script]` | Save the 16:9 image (PPM) of each frame between A and B |
| `--grabar FILE` / `--reproducir FILE` | Record the run to a `.gnginp` file / play one back (any mode; frames keep the recording's numbering). With `GNG_RECF=N`, prints which board frame is the recording's frame N (the **F** counter on screen) |
| `--exportar RECORDING OUTPUT [--sin-filtros]` | Export to video. Without an info block the filters come from `GNG_EXPORT_LOOK="16:9,aspect43,scanlines,crt,curve"`; `GNG_REC_META` sets the info block of test recordings |
| `--film frames step dir` | Save frames for `tools/film.py` |
| `--wav frames file` | Record the audio (`--salida 1` stereo, `--hq` high quality) |
| `--latch file` | Inject sound commands instead of playing |
| `--version id` | Choose the version (e.g. `makaimurg`) |
| `--nivel n`, `--arma n`, `--dios` | Debug mode: starting level, weapon, god mode |
| `--dsw XXYY` | DIP switches in hex: DSW1 = XX, DSW2 = YY |
| `--ciclos frames file` | Per-frame CPU state for `tools/compare_ciclos.py` |
| `--render capture png` | Render a capture with the port's video code |

<a id="adding-a-version"></a>
## ➕ Adding a version

1. **Check which chips differ** from gngb (CRC, similarity).
2. **Find its data** with `python3 tools/find_version_data.py gg4 gg3 gg5`: it finds `ram_code` and
   the hook addresses. Without code in RAM: `ram_code="ninguno"`.
3. **Add the entry** to `tools/versions.py` and to `src/prepare/versions.c`, with the name in English,
   and its translations to `lang/*.txt`. `make` only compiles what is new.
4. **Check** with `make check-prepare` that both tables match.

<a id="languages"></a>
## 🌍 Languages

- English is built into the program (`src/lang_en.def`) and is the fallback: anything missing in a
  translation is shown in English.
- Other languages are text files in `lang/` with `KEY = TEXT` lines, and need no recompiling. To add
  one, get the English texts with `python3 tools/check_lang.py --template > lang/fr.txt` (French in
  this example) and translate the right-hand side.
- `python3 tools/check_lang.py lang/xx.txt` reports missing or extra keys, mismatched `%d`/`%s` and
  texts that do not fit on screen.

**The letters.** The ROM font only has capitals, digits and a few symbols:

| Character | How it is drawn |
|---|---|
| Accents, diaeresis, Ñ, Ç | Over (or under) the ROM letter |
| ¿ ¡ | ? and ! rotated |
| Down arrow | The ROM's up arrow rotated |
| Cyrillic that looks Latin (А, В, Е, К, М...) | That ROM letter (`src/cyr_font.h`) |
| И, Я | The ROM's N and R mirrored |
| Rest of the Cyrillic | Drawn by the port in the same 2-pixel style, also for the port's own font and the small panel font |

<a id="windows"></a>
## 🪟 Windows

- `src/platform.c` holds everything that differs (folders, file listing, threads); the rest is
  portable C and SDL2.
- **On Windows**, with MSYS2 (MINGW64 terminal), `make` builds `build/gng.exe`, embeds the icon
  (`src/gng.rc`, `tools/gng-recomp.ico`) and copies `SDL2.dll`.
- **From Linux**, with mingw-w64 (`sudo pacman -S mingw-w64-gcc wine`) and the
  `SDL2-devel-2.x-mingw` package from SDL's releases:
  - `make win SDL2_MINGW=/path/x86_64-w64-mingw32` builds `build/win/gng.exe` (objects in
    `build/win/`, so they do not mix with the Linux build) and copies `SDL2.dll`;
  - test it from the project root with `wine build/win/gng.exe`;
  - `CONSOLE=1` keeps the console window to see the messages.
- `instalar.bat` / `instalar.ps1` install per user (no administrator rights) in
  `%LOCALAPPDATA%\Programs\gng-recomp`, with Start menu shortcuts and an entry in Installed apps
  (`HKCU\...\Uninstall\gng-recomp`).

<a id="testing-on-other-distributions"></a>
## 🐧 Testing on other distributions

`tools/probar_distros.sh [debian ubuntu fedora arch]` checks that the installation guide works on
each distribution:

1. It starts a disposable container per distribution (podman or docker), with the project mounted
   read-only.
2. It installs only the packages listed in the installation guide.
3. It runs `tools/prueba_compilacion.sh` inside, which builds from a clean copy (like a `git clone`:
   no `build/`, `out/` or ROMs in the tree), checks there are no compiler warnings, runs the RAM
   test against MAME (if `out/ram_mame.bin` exists) and tests `instalar.sh` and `desinstalar.sh`.

Logs go to `out/distros/<distro>.log`. `tools/prueba_compilacion.sh` also works on its own, to check
that a fresh clone builds on your computer.

<a id="project-history"></a>
## 📜 Project history

By phases. What each published version brought is in the [changelog](../CHANGELOG.md).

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
| 17-25 | Other distributions, Windows, macOS, Cyrillic and Russian, full gamepad support, VSync |
| Later | Save state slots, game recording and player, video export, long test against MAME, 16:9 playable up to the edges, achievements and records |
| Engine | Tools in C, engine without the game with TinyCC inside, `roms` folder and `gng --prepare`, ROMs in 7z, Recomp Launcher, English as the base language |

---

<div align="center">
<sub>[🏠 README](../README.md) · [🚀 Installation](INSTALL.md) · [🎮 Manual](MANUAL.md) · [💾 ROMs](../roms/README.md) · **🛠️ Development** · [🔌 Hardware](HARDWARE.md)</sub>
</div>
