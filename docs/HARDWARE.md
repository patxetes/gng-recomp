<div align="center">

# 🔌 Hardware notes

**Inside the *Ghosts'n Goblins* board: memory, graphics, sound and game variables**

<sub>[🏠 README](../README.md) · [🚀 Installation](INSTALL.md) · [🎮 Manual](MANUAL.md) · [💾 ROMs](../roms/README.md) · [🛠️ Development](DEVELOPMENT.md) · **🔌 Hardware** · [Leer en castellano](HARDWARE.es.md)</sub>

</div>

> [!NOTE]
> **You don't need any of this to play.** These are reference notes gathered while building the
> port. Main source: MAME's driver,
> [`src/mame/capcom/gng.cpp`](https://github.com/mamedev/mame/blob/master/src/mame/capcom/gng.cpp);
> the rest comes from disassembling the game and from the port itself. Addresses are those of
> `gngb` unless stated otherwise.

- [🧱 The board](#the-board)
- [🎨 Graphics](#graphics)
- [🗺️ Main CPU memory map](#main-cpu-memory-map)
- [🎵 Sound CPU memory map](#sound-cpu-memory-map)
- [🧠 The main program](#the-main-program)
- [🔊 The sound board](#the-sound-board)
- [📌 RAM variables](#ram-variables)
- [🎚️ DIP switches](#dip-switches)
- [🏰 Level map](#level-map)
- [🏆 The game's high-score table](#the-games-high-score-table)

<a id="the-board"></a>
## 🧱 The board

| Component | Detail |
|---|---|
| Main CPU | Motorola 6809 at 1.5 MHz |
| Sound CPU | Zilog Z80 at 3 MHz |
| Sound | 2 × Yamaha YM2203 (FM + SSG) |
| Screen | 256×224 visible, horizontal, ~60 Hz |

```mermaid
flowchart LR
    ROM["ROM gg3-gg5<br/>(program)"] --> CPU["6809<br/>1.5 MHz"]
    IN["Inputs and DIPs<br/>3000-3004"] --> CPU
    CPU -->|video RAM, sprites, palette, scroll| VID["Video<br/>characters + background + sprites"]
    CPU -->|command at 3A00| Z80["Z80<br/>3 MHz"]
    Z80 --> YM1["YM2203 #1"]
    Z80 --> YM2["YM2203 #2"]
    YM1 --> SP["Speaker (mono)"]
    YM2 --> SP
```

<a id="graphics"></a>
## 🎨 Graphics

| Layer | ROMs | Size | Bits/pixel | Count | Transparent |
|---|---|---|---|---|---|
| Characters | gg1 | 8×8 | 2 | 1024 | colour 3 |
| Background | gg6–gg11 | 16×16 | 3 | 1024 | (opaque*) |
| Sprites | gg12–gg17 | 16×16 | 4 | 1024 (768 used) | colour 15 |

\* Background tiles with bit 3 of their attribute set: their colours 0 and 6 are drawn behind the
sprites and the rest in front.

- **The palette is not in ROM:** the CPU writes it to RAM. 256 colours of 12 bits: byte at
  0x3800+i = RRRRGGGG, byte at 0x3900+i = BBBBxxxx (MAME calls the 0x3900 half "palette" and the
  0x3800 half "palette_ext").
- **Sprites are one frame late:** at each vblank the board copies 0x1E00-0x1FFF to a buffer and
  draws from it.
- `tools/render_frame.py` matches MAME on every pixel except moving sprites (because of that
  one-frame delay).

<a id="main-cpu-memory-map"></a>
## 🗺️ Main CPU memory map

As implemented in `src/runtime.c`:

| Address | Use |
|---|---|
| 0000-1DFF | Work RAM |
| 1E00-1FFF | Sprite RAM |
| 2000-27FF | Character layer video RAM |
| 2800-2FFF | Background video RAM |
| 3000-3004 | Inputs: system, player 1, player 2, DIP 1, DIP 2 |
| 3800-39FF | Palette |
| 3A00 | Command to the sound CPU |
| 3B08-3B0B | Background scroll X/Y |
| 3C00 | Watchdog |
| 3D00-3D07 | Flip screen, coin counters |
| 3E00 | Bank select (values 0 to 4) |
| 4000-5FFF | Banked window (8 KB): pages 0-3 of gg5, or gg4 |
| 6000-7FFF | Fixed ROM (second half of gg4) |
| 8000-FFFF | Fixed ROM (gg3), with the interrupt vectors at the end |

<a id="sound-cpu-memory-map"></a>
## 🎵 Sound CPU memory map

| Address | Use |
|---|---|
| 0000-7FFF | ROM (gg2) |
| C000-C7FF | RAM |
| C800 | Command from the 6809 |
| E000-E001 | YM2203 #1 |
| E002-E003 | YM2203 #2 |

<a id="the-main-program"></a>
## 🧠 The main program

| Entry point | What it does |
|---|---|
| **RESET → 6000** | Initialises sprites, video RAM and scroll, selects bank 3 and jumps to 54FF |
| **IRQ → 65C4** | Once per frame: watchdog, frame counter in `$20`, bank switching and dispatch through a jump table according to the game state (`$02`) |
| **FIRQ, NMI, SWI** | Unused (they point to FFFF) |

- **Jump tables everywhere** (`ldu #table` + `jmp [b,u]`); the table usually sits just before the
  first routine it points to.
- **Animations are data "scripts"** passed in U (`ldu #data` + `jmp routine`).
- **Code in RAM:** at start-up the game copies a ROM checksum routine from 55D1 (bank 3) to RAM at
  1A00 and runs it there. It is the only code that runs from RAM (the prototype does not do it).
- **Command queue:** the game requests jobs (texts, score display...) with routine 6909 (command
  word in D) and the main loop runs them (table 6188).
- **Coins** (routine 67B3, in the IRQ): keeps 4 frames of history of the coin slot and only accepts
  the pattern "released, released, pressed, pressed" (a 1-frame press is rejected). After
  accepting, ~12 frames of processing. During a game the coin is accepted silently (7950 skips the
  sound if `$28` = 1). The frontend turns each key press into a 4-frame pulse plus 3 released
  frames, like a real coin mechanism, queueing fast presses.
- **Invulnerability (`$AD`):** counter after a hit (Arthur blinks while it is above 0). The
  Arthur–enemy (`F0FB`) and Arthur–enemy shot (`F530`) collision routines start with `ldb <$AD` /
  `bne rts`; god mode uses a recompiler hook to jump to that `rts` without the blinking.
- **Weapons:** the icon in the score display is drawn by changing palette colours (routine 523F,
  command 08). Maximum projectiles on screen per weapon (table 9FA9): torch 2, lance 3, axe 2,
  shield 3, dagger 3.

<a id="the-sound-board"></a>
## 🔊 The sound board

- Z80 at 3 MHz in interrupt mode 1, stack at C800, IRQ 4 times per frame.
- Reads the 6809's command at C800; writes to the YM2203 with `ld (hl),reg` + `ld a,(de)` +
  `ld (bc),a` (E002/E003 for the second chip). It never reads the YM2203 status: the periodic IRQ
  sets the pace.
- Sound commands seen in a game: 35 coin, 36 start, 3C/3D/3A music, 06 lance (on the first chip's
  SSG), FF = separator after each command.
- The YM2203's SSG runs at the chip clock (tone = 1.5 MHz / (16 × period)); at clock/2 every effect
  came out an octave lower than in MAME.
- Mix calibrated against MAME with commands 01-30 (`tests/sonidos_*.txt`): FM gain 0.060 (over each
  chip's fm/8192) and SSG gain 0.42 (over the sum of the 3 channels, 0..1 each), plus a ~10 Hz
  high-pass.
- The generated music is tuned to A 440 Hz (checked on the spectrum).

<a id="ram-variables"></a>
## 📌 RAM variables

Names in `src/gamevars.h`.

| Address | What it is |
|---|---|
| `$02` | Mode (1 attract, 2 game) |
| `$05`, `$08`, `$0B`, `$0E` | Sub-states of each mode (`$05` in a game: 1 playing, 2 game over, 3 initials entry, 4 continue screen) |
| `$10-$11` / `$12-$13` | Write / read pointers of the command queue (0100-013F) |
| `$20` | Frame counter |
| `$22-$23` | Credits |
| `$26` | Two-player game |
| `$27` | Current player |
| `$28` | 1 during a game |
| `$40` / `$41` | DIP switches 1 and 2 (inverted) |
| `$57` | Difficulty (value from the difficulty table) |
| `$58-$59` / `$5A-$5B` | Minimum / maximum scroll of the level |
| `$5C` / `$5E` | Vertical limits (in block rows) |
| `$60` | Lives |
| `$63` | Extra lives already awarded |
| `$65` | Next extra life |
| `$68-$6B` | Score (BCD) |
| `$6C-$6D` | Pointer to the current map block |
| `$71` | 0 during the princess intro, 1 afterwards |
| `$72` | Level (0-6) |
| `$73` | Weapon: 0 torch, 1 lance (the starting one), 2 axe, 3 shield (cross in Japan), 4 dagger |
| `$81` | Mid-level checkpoint reached |
| `$91` | Event index per section |
| `$9C-$9D` / `$9E-$9F` | Absolute camera X / Y |
| `$AA-$AB` | Time left, in seconds |
| `$AD` | Invulnerability counter |
| `$D0-$D3` | Top score (BCD) |
| `$0440-$046F` | Copy of `$0060-$008F` for the waiting player (swapped at `77EC`) |
| `$1518-$1571` | The game's high-score table (see below) |

```mermaid
flowchart LR
    A["Game starts<br/>6C03: level 0, 3 lives"] --> B["Princess intro<br/>ends with clr $72 (7378)"]
    B --> C["$71 = 1<br/>6C65 prepares the level<br/>from $72 and $81"]
    C --> D["Level finished (7543)<br/>$72 + 1, checkpoint<br/>cleared (6C53)"]
    D --> C
```

- The debug level select writes `$72` right when the intro ends.
- After the 7th level, `$72` wraps to 0.

> [!CAUTION]
> During the start-up RAM test, memory is filled with patterns: writing to RAM from outside at that
> moment makes the test fail.

<a id="dip-switches"></a>
## 🎚️ DIP switches

Checked against the game's own test screen. The game re-reads them every frame (routine 622C,
storing the inverted values in `$40`/`$41`). Active low.

| DSW | Bits | Function |
|---|---|---|
| 1 | 0-3 | Coinage: 0 free play, 1 4C/3P, 2 4C/1P, 3 3C/4P, 4 3C/2P, 5 3C/1P, 6 2C/5P, 7 2C/3P, 8 2C/1P, 9 1C/7P, A 1C/6P, B 1C/5P, C 1C/4P, D 1C/3P, E 1C/2P, F 1C/1P |
| 1 | 4 | Which coin slot the coinage applies to (1 = slot 1); the other stays at 1C/1P |
| 1 | 5 | Demo sound: 0 = on |
| 1 | 6 | Test mode: 0 = on |
| 1 | 7 | Flip screen: 0 = on |
| 2 | 0-1 | Lives: 3 = 3, 2 = 4, 1 = 5, 0 = 7 |
| 2 | 2 | Cabinet: 0 = upright, 1 = cocktail |
| 2 | 3-4 | Extra life: 3 = 20K 70K and every 70K, 2 = 30K 80K and every 80K, 1 = 20K and 80K, 0 = 30K and 80K |
| 2 | 5-6 | Difficulty: 2 = easy, 3 = normal, 1 = hard, 0 = very hard (index into the difficulty table) |
| 2 | 7 | Unused, except in makaimur (Japan A): invincibility, 0 = on (read in the collision routines: `lda <$41 ; bita #$80`) |

- MAME's defaults: DSW1 = DF (demo sound on), DSW2 = FB (upright).
- Register 3D00 (flip): the game writes 1 for a normal picture and 0 for flipped; the hardware
  rotates the whole picture 180 degrees. In cocktail mode the game flips it on player 2's turn.

<a id="level-map"></a>
## 🏰 Level map

Used by the 16:9 mode. Game routines: 8262/8328 (read the map into a buffer at 0380-03DF) and 86B1
(copy one column from the buffer to the background, bottom to top). The game writes each new
16-pixel column just as the scroll passes a multiple of 16, 257 pixels from the left edge: off
screen there is correct scenery only on the left.

```mermaid
flowchart LR
    P["$6C-$6D<br/>current block"] --> B2["Bank 2: grid of<br/>256×256 blocks (32 wide)"]
    B2 -->|"4200 + block × 2"| B0["Bank 0: 8×8 metatiles<br/>of 32×32, by columns"]
    B0 --> B1["Bank 1: 8-byte metatile<br/>4 tiles of 16×16 + attributes"]
```

- **`$6C-$6D`:** pointer to the current block (page 4000; bits 0-4 the block column, bits 5-8 the
  row). It advances when the scroll passes 239 within 256: absolute X of the left edge =
  256 × (ptr & 0x1F) + ((sx + 17) & 255) − 17.
- **Bank 2:** grid of 256×256 blocks (32 wide, rows of 0x20 bytes); at 4200 + block × 2, the
  address of its metatiles.
- **Bank 0:** 4000 + block × 0x40: 8×8 metatiles of 32×32, by columns.
- **Bank 1:** 8-byte metatile: tile codes (left column top and bottom, right column top and
  bottom), then their attributes in the same order.
- **Buffer row** for row r of the video map: j = (`$064E` & 0x10) + 31 − r (+32 for the rows before
  the wrap if the screen crosses row 31); j / 16 − 1 is the block row relative to `$6C-$6D`.
- It matches the screen in the 7 levels of the normal and bootleg versions; the prototype stores
  its map differently.
- **Level limits:** `$58-$59` minimum scroll (advances with the game), `$5A-$5B` maximum scroll
  (left edge of the last screen), `$5C`/`$5E` vertical limits. Outside those limits the map
  contains pieces of other levels.
- **Where each level is** (X in pixels): 1, 0-3583; 2, 3584-7167; 3, 0-3583; 4, 3584-6655;
  5, 6656-7423; 6, 7424-7935; 7, 7936-8191. Those that share the same X are in different rows of blocks.
- **Leftovers in the map:** the first column of level 2 has half a bush of level 1, and in level 6 the
  high floor at the right ends two tiles before the wall. The arcade is like that; 16:9 changes it in
  the PLAYABLE margins ([video_map_fix](DEVELOPMENT.md#the-runtime)).
- **Animated tiles:** the game changes the tile code in video RAM (level 2 house: F0→F6, F8→FE...);
  the ROM map holds the base frame.

### Objects and sprites

- **Objects** (enemies, etc.): absolute X at −10,x and Y at −7,x (16 bits). The game keeps them
  alive between −64 and +320 pixels from the camera (E2D5). Each enemy type has its own way of being
  spawned, almost always 256 pixels from the camera; some spawners place them relative to the
  camera (EB43-EB6F: `ldd ,u++ / addd <$9c / std -10,y`).
- **Sprite list** (routine F841): screen X = (X + anchor − camera) AND 0x1FF; bit 8 goes to bit 0
  of the attribute and the board draws it as X − 256. So an object at 256-299 pixels (bit 8 set,
  low byte 0-43) is in the list even though it is not visible; one on the left has bit 8 set and a
  high low byte.

> [!IMPORTANT]
> The game only adds to the list what it considers visible (routine 8E41, `-15,x`). That flag is
> not only for drawing: the collision routines (F0FB, F530...) and several enemies read it too, so
> an object that is not "visible" cannot be hit.

- **Left scroll limit** (routine EEE6): `$58` = furthest camera position − 256. The camera can
  never go back more than one screen.

> [!TIP]
> To investigate memory reads and writes: compile `runtime.c` with `-DGNG_WRLOG` and fill in
> `wr_log` / `rd_log` (`dbg_pc` gives the code block being executed).

<a id="the-games-high-score-table"></a>
## 🏆 The game's high-score table

- **`$1518-$152B`** (gngprot: `$1508`): 10 big-endian pointers, in rank order.
- **`$152C-$1571`:** 10 entries of 7 bytes: score in BCD (4 bytes; 00 01 00 00 = 10,000) and 3
  ASCII characters. Defaults: Yuk, Fum, Mik, Tom, Tan, Kei, Rum, May, Oot, Hor, all with 10,000.
- The table lives in RAM only, so it is lost when the board is switched off.

When a game ends with a score that makes the table:

```mermaid
flowchart LR
    A["Game over"] --> B["Replaces the last entry<br/>and rebuilds the pointers"]
    B --> C["INITIAL screen<br/>name '...'; each letter<br/>is written immediately"]
    C --> D["Continue?"]
    D -->|no| E["$02 = 1 (attract)"]
```

---

<div align="center">
<sub>[🏠 README](../README.md) · [🚀 Installation](INSTALL.md) · [🎮 Manual](MANUAL.md) · [💾 ROMs](../roms/README.md) · [🛠️ Development](DEVELOPMENT.md) · **🔌 Hardware**</sub>
</div>
