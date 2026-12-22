<div align="center">

# 💾 ROMs guide

**The 14 versions of *Ghosts'n Goblins*: what each one needs and what changes**

<sub>[🏠 README](../README.md) · [🚀 Installation](../docs/INSTALL.md) · [🎮 Manual](../docs/MANUAL.md) · **💾 ROMs** · [🛠️ Development](../docs/DEVELOPMENT.md) · [🔌 Hardware](../docs/HARDWARE.md) · [Leer en castellano](README.es.md)</sub>

</div>

Put the zip files of the versions you own in this folder. `make` builds every version whose chips it
finds. If you use the [engine package](../docs/INSTALL.md#engine-package), leave them in the `roms`
folder next to the program instead; the rest of this guide applies just the same.

> [!IMPORTANT]
> **`gngb.zip` is required**; every other version is optional. Git ignores this folder: nothing you
> put here is ever uploaded.

- The names of the zip files, and of the files inside them, do not matter: **each chip is recognised
  by its CRC**.
- With the [engine](../docs/INSTALL.md#engine-package) they can be in **zip or 7z**. `make` only reads
  zip.
- MAME "split" sets only contain the chips that differ from their parent. The missing ones are taken
  from the other sets in this folder, so **keep the parent sets** (`gng.zip`, `gngb.zip`) next to
  them.
- Supported sets are those of the `gng` driver in MAME 0.289. Older MAME versions sometimes used
  other names (see [makaimurbbl](#makaimurbbl)).
- The full technical list (chips, CRCs, code addresses) is in
  [`tools/versions.py`](../tools/versions.py).

- [📋 Overview](#overview)
- [🕹️ The versions](#the-versions)
- [🔍 Differences between official revisions](#differences-between-official-revisions)
- [🌏 Differences between regions](#differences-between-regions)
- [🥚 Common curiosities](#curiosities)
- [📖 Sources](#sources)

<a id="overview"></a>
## 📋 Overview

| MAME set | MAME description | Menu name | What changes compared with gngb |
|---|---|---|---|
| [gngb](#gngb) | World? set 3 | WORLD 3 | (the base) |
| [gng](#gng) | World? set 1 | WORLD 1 | program |
| [gnga](#gnga) | World? set 2 | WORLD 2 | Japanese graphics only (cross, Japanese characters) |
| [gngc](#gngc) | World? set 4 | WORLD 4 | program |
| [gngt](#gngt) | US (Taito America license) | USA | program |
| [makaimur](#makaimur) | Makaimura, Japan revision A? | JAPAN A | program, cross, invincibility switch |
| [makaimurb](#makaimurb) | Makaimura, Japan revision B | JAPAN B | program, cross, Japanese characters |
| [makaimurc](#makaimurc) | Makaimura, Japan revision C | JAPAN C | program, cross |
| [makaimurg](#makaimurg) | Makaimura, Japan revision G | JAPAN G | program, cross |
| [gngprot](#gngprot) | prototype | PROTOTYPE | program, backgrounds, some sprites, sound |
| [gngbl](#gngbl) | bootleg with Cross | BOOTLEG CROSS | cross, sound program |
| [gngbla](#gngbla) | bootleg | BOOTLEG (A) | gng's program, cross |
| [gngblita](#gngblita) | Italian bootleg, harder | BOOTLEG ITALY | gng's program with patches |
| [makaimurbbl](#makaimurbbl) | Makaimura, Japan revision B bootleg | BOOTLEG JAPAN | makaimurb's program |

> [!NOTE]
> **"Cross":** in the Japanese versions (and some bootlegs) weapon number 3 is a cross instead of
> the shield of the export versions.

### Program families

Comparing the 6809 programs byte by byte, the 14 versions use **10 different programs**:

```mermaid
flowchart LR
    subgraph P1["gngb's program"]
        gngb --- gnga --- gngbl
    end
    subgraph P2["gng's program"]
        gng --- gngbla
        gng -.->|30-byte patch| gngblita
    end
    subgraph P3["makaimurb's program"]
        makaimurb --- makaimurbbl
    end
    subgraph P4["One of their own each"]
        gngc
        gngt
        makaimur
        makaimurc
        makaimurg
        gngprot
    end
```

For sound, all of them use the same program except gngprot and gngbl, which share a different one.

### Difficulty

The DIP switch difficulty selects one value from a 4-byte table stored in the program and copies it
to `$57`. Found by comparing the programs:

| Versions | Easy | Normal | Hard | Very hard |
|---|---|---|---|---|
| All the official versions, gngbl, gngbla, makaimurbbl | 0 | 6 | 24 | 32 |
| gngprot | 4 | 0 | 24 | 32 |
| **gngblita** | **24** | **32** | **48** | **128** |

<a id="the-versions"></a>
## 🕹️ The versions

### gngb

*World? set 3*: **the base of the project**. This is the dump the port was built from: the version
used for the verification against MAME, and the one every other version is compared with.

### gng

*World? set 1*: MAME's parent set, with its own program. MAME's source marks it as "rev c?", a guess
about its revision.

- Its program is identical, byte for byte, to that of the bootleg [gngbla](#gngbla).

### gnga

*World? set 2*: same program as gngb, with the graphics of the Japanese board.

- Exactly the same 6809 program as gngb; the graphics change: the cross instead of the shield, and
  the Japanese character set (characters 512 to 1023, shared with [makaimurb](#makaimurb)). The
  title screen looks the same as gngb's.
- According to MAME, it is a newer board with visible wires and mask ROMs, whose labels read
  "CAPSOM" instead of Capcom. It has the cross as a weapon sprite but still shows the shield icon in
  the tiles.
- Its graphics chips are 32 KB instead of 16 KB; in one of them the second half is empty (all bytes
  FF).
- It is the most recent find: according to TCRF it was discovered and added to MAME in February
  2026, which made MAME renumber the world sets (this one became World 2).

### gngc

*World? set 4*: its own program. According to TCRF it is probably the last revision, yet in several
details (stage 6 unicorns, skeleton and boss hit points) it matches the Japanese revisions rather
than the other world sets. See the
[comparison of official revisions](#differences-between-official-revisions).

### gngt

*US version, licensed to Taito America*: its own program. MAME lists its boards as 85606-A-4 (CPU
and sound) and 85606-B-3 (video).

- Its title screen changes the copyright notice (see
  [differences between regions](#differences-between-regions)).

### makaimur

*Makaimura, Japan revision A?*: its own program, with the cross.

- It is the only version with a **factory invincibility switch** (DSW2 bit 7, unused in the other
  versions): the game checks it in its collision routines. The port shows it as GAME > INVINCIBLE
  only with this version.
- According to TCRF, its sound test has two bugs (each track plays only once per press, and music
  never stops once started), and it has no ROM/RAM check at start-up. See the
  [comparison of official revisions](#differences-between-official-revisions).

### makaimurb

*Makaimura, Japan revision B*: its own program, with the cross and the Japanese character set
(characters 512 to 1023 differ). MAME identifies its boards as 85606-A-3 / 85606-B-3.

### makaimurc

*Makaimura, Japan revision C*: its own program, with the cross. See the
[comparison of official revisions](#differences-between-official-revisions).

### makaimurg

*Makaimura, Japan revision G*: its own program, with the cross. See the
[comparison of official revisions](#differences-between-official-revisions).

### gngprot

*Prototype*: unfinished by origin, with its own program, backgrounds, part of the sprites and sound
program.

- It is the only version that does not copy its ROM check routine to RAM.
- It stores the level maps in a different way, so in 16:9 its side margins stay black.
- Its high-score table is at `$1508` instead of `$1518`.
- Its difficulty table is 4 / 0 / 24 / 32: on this board "normal" is actually easier than "easy".
- It shares its sound program with [gngbl](#gngbl).
- According to TCRF, it plays a short tune after each boss that the final game never uses (track 39).

### gngbl

*Bootleg with Cross*: gngb's program with the cross sprites of the Japanese versions and the
prototype's sound program.

### gngbla

*Bootleg*: an exact copy of [gng](#gng)'s program, with the cross.

> [!IMPORTANT]
> Its zip does not include the chip for addresses 4000-7FFF: it is gng's (`mm_c_04`, CRC 4f94130f),
> so **it also needs `gng.zip`**.

- It was added to MAME in version 0.276.

### gngblita

*Italian bootleg, harder*: gng's program with 30 bytes changed:

1. **Difficulty:** the table becomes 24 / 32 / 48 / 128, so its "normal" is the original "very
   hard", and its "very hard" goes far beyond anything in the official versions.
2. **Timer:** a new routine checks whether the time is already 0 before subtracting; if so it goes
   straight to "time over". Without that check the counter could wrap from 0 to 65535 seconds.
3. **ROM test removed:** the call to the checksum routine is replaced with NOPs.
4. One byte at 4000 changes (CC → 04); its purpose is unknown.

### makaimurbbl

*Makaimura, Japan revision B bootleg*: an exact copy of [makaimurb](#makaimurb)'s program, in chips
of different sizes and arrangement.

- According to MAME, its sprites are those of gng, so it has the **shield** instead of the cross,
  and its zip does not include the sprite and character chips (they are taken from the parent set).

> [!TIP]
> In MAME 0.272 and 0.273 this set was called **makaimurba** ("Japan revision B, alt GFX"); later
> versions renamed it makaimurbbl. If you are looking for makaimurba, this is it.

<a id="differences-between-official-revisions"></a>
## 🔍 Differences between official revisions

[The Cutting Room Floor](https://tcrf.net/Ghosts%27n_Goblins_(Arcade)) (TCRF) compares the eight
official revisions using the current MAME names. In February 2026 a previously unknown world set
was found and MAME renumbered the world sets (the new one became World 2), so older sources use
different numbers.

The probable release order, according to TCRF:

```mermaid
flowchart LR
    A["Japan A"] --> C["Japan C"] --> W1["World 1"] --> US["USA"] --> W2["World 2"]
    W2 --> G["Japan G"] --> W3["World 3"] --> W4["World 4"]
```

| | Japan A<br>makaimur | Japan C<br>makaimurc | Japan G<br>makaimurg | USA<br>gngt | World 1<br>gng | World 2<br>gnga | World 3<br>gngb | World 4<br>gngc |
|---|---|---|---|---|---|---|---|---|
| Invincibility switch | yes | no | no | no | no | no | no | no |
| ROM/RAM check at start-up | no | yes | yes | yes | yes | yes | yes | yes |
| Sound test bugs | yes | no | no | no | no | no | no | no |
| Boss scroll bug | yes | yes | no | yes | no | no | no | yes |
| Attract mode crash | ? | ? | no | ? | ? | yes | yes | ? |
| Low-time alarm bug | no | no | no | no | yes | yes | yes | yes |
| Unicorns at the start of stage 6 | 1 | 2 | 1 | 2 | 2 | 2 | 2 | 1 |
| Last skeleton of stage 6 | far | far | far | near | near | near | near | far |
| Hit points of each stage 6 boss | 4 | 4 | 4 | 8 | 8 | 8 | 8 | 4 |

| Bug | What happens |
|---|---|
| **Sound test** | In Japan A a track can only be played once per button press, and music never stops once started |
| **Boss scroll** | Scrolling a boss off screen destroys it and the game acts as if it had been defeated (easiest in stages 4 and 5) |
| **Attract mode crash** | The demo is pseudo-random; left running for many hours, it eventually crashes at the level 1 gate (seen at least in World 2 and 3) |
| **Low-time alarm** | Once the alarm starts it never stops, even if the timer is reset in a new part of the level |
| **Stage 6 skeleton** | When it is next to the ladder, the player has to climb up to wake it and climb back down to avoid being hit |

> [!NOTE]
> These are TCRF's findings; they have not been checked one by one in the port. The bootlegs
> [gngbla](#gngbla) and [gngbl](#gngbl) have exactly the same program as World 1 and World 3
> respectively.

<a id="differences-between-regions"></a>
## 🌏 Differences between regions

Also from TCRF:

- **Cross:** the Japanese cross and the export shield are only cosmetic; both weapons behave the
  same.
- **Stage 6:** the last climb before the two final bosses is harder in the Japanese revisions: there
  is one more Red Arremer (one of them invisible until the player gets close), and every nook with
  one ogre in the export versions has two.
- **US title screen:** the Taito version changes the copyright notice: the year in Arabic numerals
  instead of Roman, Taito America instead of Capcom, and a "licensed from Capcom" line.

<a id="curiosities"></a>
## 🥚 Curiosities common to all versions

According to TCRF:

- The sound program contains a hidden message from its programmer, **Toshio Arima**, starting at
  address 003E of the audio CPU.
- The graphics include an unused alternative design for the TIME indicator, a cursor (probably for
  the name entry screen) and unused "!?" and "!!" glyphs.
- One short music track (number 39) is not used in the final game; it played after defeating a boss
  in the prototype.

<a id="sources"></a>
## 📖 Sources

| Source | What it provides |
|---|---|
| MAME, `gng` driver: [`src/mame/capcom/gng.cpp`](https://github.com/mamedev/mame/blob/master/src/mame/capcom/gng.cpp) | Set list, board notes, invincibility switch, ROM contents |
| Arcade Database (arcadeitalia): [makaimurba](https://adb.arcadeitalia.net/dettaglio_mame.php?game_name=makaimurba), [gngbla](https://adb.arcadeitalia.net/dettaglio_mame.php?game_name=gngbla) | The rename to makaimurbbl and the first MAME version with gngbla |
| The Cutting Room Floor: [Ghosts'n Goblins (Arcade)](https://tcrf.net/Ghosts%27n_Goblins_(Arcade)) | Revision and regional differences, unused content, hidden message (in turn crediting Insert Coyne and its own research) |
| This project ([`tools/versions.py`](../tools/versions.py)) | The program families, difficulty tables, the gngblita patch and gnga's 32 KB chips, from comparing the ROMs byte by byte while adding each version |

---

<div align="center">
<sub>[🏠 README](../README.md) · [🚀 Installation](../docs/INSTALL.md) · [🎮 Manual](../docs/MANUAL.md) · **💾 ROMs** · [🛠️ Development](../docs/DEVELOPMENT.md) · [🔌 Hardware](../docs/HARDWARE.md)</sub>
</div>
