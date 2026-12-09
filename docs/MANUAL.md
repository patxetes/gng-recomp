# User manual

**[Leer en castellano](MANUAL.es.md)** · [Back to the README](../README.md)

- [Controls](#controls)
- [The configuration menu](#the-configuration-menu)
- [Two players](#two-players)
- [Changing version](#changing-version)
- [Video](#video)
- [Sound](#sound)
- [High scores](#high-scores)
- [Debug mode](#debug-mode)
- [Custom loading screen](#custom-loading-screen)

The menu is shown in English, Spanish or Russian (Tab > SYSTEM > LANGUAGE). The first
time, the language of the system is used. The texts of the game itself (score
display, GAME OVER...) are those of the original board.

## Controls

Default controls. Every player control can be changed in
**Tab > SYSTEM > CONTROLS**.

| Action | Player 1: keyboard | Player 2: keyboard | Gamepad (one per player) |
|---|---|---|---|
| Insert coin | 5 | 6 | Select / Back |
| Start | 1 | 2 | Start |
| Move | arrow keys | U H J K | D-pad or stick |
| Fire | Left Ctrl or Z | A | X or B |
| Jump | Left Alt or X | S | A |

The first gamepad connected belongs to player 1 and the second to player 2.

Port keys (fixed, they cannot be assigned to the players):

| Action | Key |
|---|---|
| Configuration menu | Tab (gamepad: Select+Start, or the central button) |
| Pause | P |
| Sound on / off | M |
| Aspect: 4:3 arcade / square pixels | F2 |
| Reset the board | F3 |
| Format: 4:3 / 16:9 | F4 |
| Fullscreen | F11 |
| Screenshot | F12 or Print Screen |
| Record the game / stop | F9 |
| Watch the last recording / stop | F10 |
| Quit | Esc (asks first: Esc or Enter again to quit) |

**Screenshots** are saved as PNG in the `capturas` folder next to the
configuration (`~/.config/gng-recomp`, on Windows `%APPDATA%\gng-recomp`), at
the board's own resolution (256×224, or 342×224 in 16:9), without the menu,
the panel or the filters.

**Recordings** (also in the **STATES AND RECORDINGS** menu: RECORD, and WATCH, where ◄ ► picks any recording, newest first, showing its version and length) store what goes into
the board on every frame, not a video: the port does exactly what the board
does, so feeding the same input again plays the same game, pixel by pixel.
The files (`.gnginp`, in the `grabaciones` folder) take a few KB per minute
and can be shared; `gng file.gnginp` plays one. A recording can start at any
moment, and cheats used while recording are part of it. Resetting the board,
loading a state or changing version ends it. When it finishes (or F10 stops
it) you carry on playing from that point. Games watched from a recording do
not enter the high score table. While recording or playing, a counter in the
top right corner shows the game time and the frame number (**F**) inside the
recording; it is the same when recording and when watching, so "F 4980" (with
P to pause on it) points to the exact moment of a problem.

Each recording also keeps a small info block: the date, the filters in use
when it started (16:9 or 4:3, aspect, scanlines, CRT, curvature) and a summary
of the game (cheats used, whether the fast CPU was on, highest level reached
and score). WATCH shows part of it next to the length: **N** and the highest
level, **T** if cheats were used and **R** if the fast CPU was on.

**Export to video.** In **STATES AND RECORDINGS**, **EXPORT** turns the
recording picked in WATCH into an MP4: 1080p at 59.637 frames per second, with
its sound. The game stays paused meanwhile, with a progress bar (Esc cancels),
and goes back to where you were when it ends. **WITH FILTERS** chooses between
the filters used when recording and the clean board image. Videos go to the
`videos` folder next to the configuration and carry the summary in their
metadata.

With filters the export is much slower (with CRT and curvature it can take as
long as the game itself, since every frame is computed at 1080p) and the file
is larger, because scanlines are a lot of fine detail for the encoder. As a
guide, a 6-minute game is around 450 MB with filters and 230 MB without. **ffmpeg** must be installed; without it the frames (PNG) and the
sound (WAV) are saved in a folder to put together later. Also from the
console, without opening the window:

```
gng --exportar file.gnginp [output.mp4] [--sin-filtros]
```

While watching a recording (with the menu closed) the port works as a player:

| Key | Gamepad | Action |
|---|---|---|
| ◄ / ► | D-pad | Speed: REW x8, x4, x2, x1, then x0.5, x1, FFWD x1.5, x2, x4, x8 (no sound outside x1) |
| P | X | Pause; while paused, ◄ / ► go one frame back / forward |
| ▲ / ▼ | D-pad | Jump 10 seconds forward / back |
| G | | Go to a frame (type `4980`) or a time (`1:23`), then Enter |
| F10 | | Take control: you carry on playing from that point |

The current speed, or the pause, shows under the counter. Rewinding goes back to
the beginning of the recording at most. Recordings only play on the port version that
made them.

While the menu is open the game is paused. Arrow keys or D-pad to move, Enter
or A to enter or change, Esc or B to go back, Tab, Start or the central button
to close. On the gamepad, coin (Select) and start count when the button is
released, so pressing Select+Start to open the menu inserts no coin.

## The configuration menu

| Entry | Contents |
|---|---|
| **VERSION** | Choose among the versions you built. See [Changing version](#changing-version) |
| **GAME** | The board's DIP switches (lives, difficulty, extra life, coinage, demo sound, cabinet, flip screen, test mode) and **DEBUG MODE**. **R** (or the gamepad's Y button) restores the factory settings |
| **SYSTEM** | What the port adds: **SOUND**, **VIDEO**, **CONTROLS**, **PROCESSOR**, **LANGUAGE** and **QUICK START** (off by default: Start, or A on the demo screen, inserts the coin itself when there are no credits) |
| **HIGH SCORES** | The top 10 of each version |
| **RESET THE BOARD** | Like switching the machine off and on |
| **QUIT THE GAME** | |

Everything is saved automatically. Lives, extra life and difficulty take
effect in the next game.

- **PROCESSOR:** ORIGINAL runs at the speed of the real board, slowdowns
  included. FAST runs at double speed, without slowdowns (games played this
  way are marked in the high scores).
- **Japan A only:** that revision has a factory invincibility switch, shown as
  GAME > INVINCIBLE only with that version.

### Remapping controls

In **SYSTEM > CONTROLS**, choose the player (1 or 2), move to an action and
press Enter, then press the key or gamepad button you want.

- The new key **replaces** the old one. Keys and buttons are separate:
  changing the key keeps the button, and vice versa.
- Delete or Backspace clears the action; Esc cancels.
- **Each key does only one thing.** If you pick a key that another action (or
  the other player) was using, it is taken from there and that action shows
  "-" until you give it a new one. For example, to give player 2 W A S D you
  then have to give them new fire and jump keys, because those were A and S.
- **RESTORE DEFAULTS** brings back the keys in the table above for that player.

## Two players

In an upright cabinet (the default) the two players share the controls and
**take turns**: when it is player 2's turn, both their controls and player 1's
work. With the board set to **cocktail** (GAME > CABINET) each player uses only
their own controls, as on the original table cabinet, and the board flips the
picture on player 2's turn so it faces them.

## Changing version

In **VERSION** you can choose any of the versions you built (see the
[ROMs guide](../roms/README.md)).

- **Outside a game**, the board restarts with the new version.
- **During a game**, the switch is postponed ("WILL SWITCH ON DEATH OR NEW
  LEVEL") and happens at the next natural moment: when Arthur loses a life, or
  when you finish the level. The other version is started quickly in the
  background and your level, checkpoint, lives, score, weapon and earned extra
  lives are restored: you carry on in the same place.
- If you lose your last life first, or it is a two-player game, the switch is
  made when the game ends.
- Choosing the current version again cancels the switch. Resetting the board
  with a switch pending starts the chosen version straight away.

## Video

**SYSTEM > VIDEO:**

| Option | Values |
|---|---|
| **FORMAT** (F4) | **4:3**, like the arcade monitor, or **16:9**, with 43 extra pixels of scenery on each side |
| **ASPECT** (F2) | **4:3 ARCADE**: the picture stretched as on the arcade screen; **SQUARE PIXELS** |
| **SCANLINES** | NO, SOFT, STRONG |
| **CRT MONITOR** | NO, SOFT, STRONG: slot mask and glow; the scanlines become the beam of a picture tube, thicker where the picture is brighter |
| **CURVATURE** | NO, LOW, MEDIUM, HIGH: the curved glass of a tube |
| **FULLSCREEN** (F11) | |
| **VSYNC** | Experimental. Syncs the picture to the monitor to avoid tearing. The board runs at 59.637 Hz, so on a 60 Hz monitor a frame is repeated now and then; on 120/144 Hz monitors each frame is shown several times. The game keeps its speed by following the sound |

The window widens or narrows when you switch between 4:3 and 16:9.

**About 16:9.** The extra scenery on the right is read from the level map in
the ROM, because the game only draws each new column just before it scrolls
in; on the left it is what the game has just drawn. Each frame the port checks
that both match. On fixed screens, or with the prototype (which stores its
maps differently), the side margins stay black. In 16:9 the game is told that
objects up to 43 pixels beyond each edge are visible, so enemies are seen
coming in the margins; this can slightly change how a game plays, since some
enemies start acting a little earlier. Adding `ampliado_como_la_placa = 1` to
`gng.cfg` turns that off.

16:9 shows parts of the levels that the original never displayed, so a few
things can look odd: an enemy waiting just off screen for its moment can be
seen in a margin before it acts, a background area can look different at the
edge (the game redraws some of it as you advance), and where the level ends
the margin is simply black. With square pixels the picture is narrower, so
the margins do not fill a 16:9 screen.

**About CRT and curvature.** With CRT MONITOR or CURVATURE enabled the picture
is generated by the processor at the size of your screen, using several
cores; any computer from recent years can do it easily. It looks best in
fullscreen or large windows.

## Sound

**SYSTEM > SOUND:** volume, mute, output and quality.

- **OUTPUT:** MONO (one speaker, like the board), STEREO (default) or WIDE
  STEREO. The board has a single speaker; in stereo its 12 voices are spread
  out: the music uses the 6 FM voices (melody and bass in the centre, the rest
  to the sides) and the sound effects use the SSG voices (one chip slightly to
  the left, the other slightly to the right).
- **QUALITY:** HIGH (default) resamples from the chips' 20.8 kHz to 48 kHz with
  a windowed-sinc filter that removes the metallic treble of plain linear
  interpolation; NORMAL is linear interpolation.

## High scores

The original game has its own high-score table (the BEST RANKING shown in the
demo). It works as on the arcade machine: it starts afresh every time the game
starts, and if you make it you enter your initials.

On top of that, the port keeps a **history** that is never cleared: the top
10 of each version. You don't have to do anything. When a game ends, if your
score makes that top 10 it is saved silently, with the stage you reached, the
date and the initials you entered in the game (or the last ones you used, if
this time you didn't make the game's table).

**Tab > HIGH SCORES** shows them version by version (Left/Right to change, or
ALL). Each score carries marks if the game was not "clean" (and is greyed out
if cheats were used):

| Mark | Meaning |
|---|---|
| **T** | Cheats: debug mode (infinite lives, frozen time, god mode, level select), weapon change or loading a save state |
| **R** | Played with the FAST processor (no slowdowns) |
| **V** | The version was changed during the game, so the score mixes two versions; it is saved under the one you finished with |

Each game over is recorded as soon as the continue screen appears, so quitting
or resetting during the countdown keeps it. A game is not recorded if you reset
the board or quit before that.

The history is stored in `~/.config/gng-recomp/puntuaciones.txt`. Each line is
**signed**: if a score is edited by hand or a made-up line is added, the
signature no longer matches and the game ignores it (with a notice in the
terminal). Deleting lines is allowed. Since the code is public this is not
unbreakable; it just means opening the file and changing a number is not
enough.

## Debug mode

Off by default, as on the original machine. Turn it on in **GAME > DEBUG MODE**;
only then do these keys work (turning it off removes any active cheat):

| Key | Action |
|---|---|
| F1 | Debug panel |
| L | Infinite lives |
| T | Freeze the timer |
| G | God mode: enemies and their shots do no harm (water, pits and the timer still do) |
| W | Change weapon during the game |
| + / − (or Page Up / Page Down) | Starting level of the next game (applied after the princess intro) |
| F5 / F7 | Save / load state in the chosen slot (10 per version) |
| F6 / Shift+F6 | Next / previous slot (also in STATES AND RECORDINGS > SLOT, which shows whether it is empty or when it was saved; Enter loads that slot) |

With a gamepad: **LB** infinite lives, **RB** freeze the timer, **LT** god mode
and **RT** change weapon (buttons assigned to a game action do not count). The
menu also gets a **DEBUG** page (Select+Start) with all of these and the
starting level, and the save state section of **STATES AND RECORDINGS**, so
everything can be done without a keyboard. In **DEBUG > CONTROLLER BUTTONS** each action (panel, lives, time,
god mode, weapon, save, load) can go on any free button or trigger, back
buttons included, or on none: press Enter and then the button; the same one
again leaves it with none.

Scores from games where any of these were used are marked **T**.

## Custom loading screen

Put a PNG image at `~/.config/gng-recomp/pantalla_carga.png` (the installer
copies it there if you tell it to). It is shown as the background while the
board starts up, with the loading text, the version and the progress bar at
the bottom, over a darkened strip so they can be read.

- Any size works: it is scaled to fit without distortion.
- **256×224** (the arcade screen) is ideal, or **342×224** if you play in 16:9,
  so the image also fills the sides.
- Delete the file to go back to the plain loading screen.
