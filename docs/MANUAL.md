<div align="center">

# 🎮 User manual

**Controls, menu, video, recordings and everything the port adds**

<sub>[🏠 README](../README.md) · [🚀 Installation](INSTALL.md) · **🎮 Manual** · [💾 ROMs](../roms/README.md) · [🛠️ Development](DEVELOPMENT.md) · [🔌 Hardware](HARDWARE.md) · [Leer en castellano](MANUAL.es.md)</sub>

</div>

The game is the arcade machine as it was; the port only adds things around it. This manual explains
how to play and what each menu option does.

The menu is shown in English, Spanish or Russian (Tab > SYSTEM > LANGUAGE); the first time, the
system language is used, or English if it is not one of them. The texts of the game itself (score
display, GAME OVER...) are those of the original board.

- [🕹️ Controls](#controls)
- [☰ The configuration menu](#the-configuration-menu)
- [👥 Two players](#two-players)
- [🔀 Changing version](#changing-version)
- [🖥️ Video](#video)
- [🔊 Sound](#sound)
- [⏺️ Recordings, videos and screenshots](#recordings)
- [🏆 High scores](#high-scores)
- [🏅 Achievements](#achievements)
- [🐞 Debug mode](#debug-mode)
- [⏳ Custom loading screen](#custom-loading-screen)

<a id="controls"></a>
## 🕹️ Controls

These are the default controls. Every player control can be changed in
**Tab > SYSTEM > CONTROLS**.

| Action | Player 1: keyboard | Player 2: keyboard | Gamepad (one per player) |
|---|---|---|---|
| 🪙 Insert coin | 5 | 6 | Select / Back |
| ▶️ Start | 1 | 2 | Start |
| ✥ Move | arrow keys | U H J K | D-pad or stick |
| 🗡️ Fire | Left Ctrl or Z | A | X or B |
| ⤴️ Jump | Left Alt or X | S | A |

The first gamepad connected belongs to player 1 and the second to player 2.

The port keys are fixed and cannot be assigned to the players:

| Action | Key |
|---|---|
| Configuration menu | Tab (gamepad: Select+Start, or the central button) |
| Pause | P |
| Sound on / off | M |
| Aspect: 4:3 arcade / square pixels | F2 |
| Reset the board | F3 |
| Format: 4:3 / 16:9 | F4 |
| Record the game / stop | F9 |
| Watch the last recording / stop | F10 |
| Fullscreen | F11 |
| Screenshot | Shift+F12 |
| Quit | Esc (asks first: Esc or Enter again to quit) |

> [!NOTE]
> On the gamepad, coin (Select) and start count **when the button is released**. That way,
> pressing Select+Start to open the menu does not insert a coin.

<a id="remapping-controls"></a>
### Remapping controls

1. In **SYSTEM > CONTROLS**, choose the player (1 or 2).
2. Move to an action and press Enter.
3. Press the key or gamepad button you want.

- The new key **replaces** the old one. Keys and buttons are separate: changing the key keeps the
  button, and vice versa.
- Delete or Backspace clears the action; Esc cancels.
- **RESTORE DEFAULTS** brings back the keys in the table above for that player.

> [!IMPORTANT]
> **Each key does only one thing.** If you pick a key that another action (or the other player) was
> using, it is taken from there, and that action shows "-" until you give it a new one. For
> example, to give player 2 W A S D you then have to give them new fire and jump keys, because
> those were A and S.

<a id="the-configuration-menu"></a>
## ☰ The configuration menu

While the menu is open the game is paused. Use the arrow keys, D-pad or left stick to move (the
right arrow also opens submenus), Enter or A to open an entry or change it, Esc or B to go back,
and Tab, Start or the central button to close it.

| Entry | Contents |
|---|---|
| **VERSION** | Choose among the versions you have. See [Changing version](#changing-version) |
| **GAME** | The board's DIP switches (lives, difficulty, extra life, coinage, demo sound, cabinet, flip screen, test mode) and **DEBUG MODE**. **R** (or the gamepad's Y button) restores the factory settings |
| **SYSTEM** | What the port adds: **SOUND**, **VIDEO**, **CONTROLS**, **PROCESSOR**, **LANGUAGE** and **QUICK START** |
| **STATES AND RECORDINGS** | Save state slot, SAVE and LOAD; RECORD, WATCH, EXPORT and WITH FILTERS for recordings, and how many you have |
| **HIGH SCORES** | The top 10 of each version |
| **ACHIEVEMENTS** | The 22 [achievements](#achievements) and the tables of records. It is not there when Recomp Launcher shows them |
| **ABOUT** | Version of the port and project website (Enter opens it in the browser). It also says which kind you have: **STANDARD**, with the game built in, or **ENGINE**, which builds it from your ROMs |
| **RESET THE BOARD** | Like switching the machine off and on |
| **QUIT THE GAME** | |

Everything is saved automatically. Lives, extra life and difficulty take effect in the next game.

| Option | What it does |
|---|---|
| **PROCESSOR** | ORIGINAL works like the one on the real board, which only just keeps up when there are many enemies. FAST has twice the power and always has time to spare. The game runs at the same speed with both and the difference is hard to notice; games played with FAST get an R in the high scores, just for information |
| **QUICK START** | Off by default. When on, Start (or A on the demo screen) inserts the coin itself when there are no credits |
| **INVINCIBLE** | Japan A only: that revision has a factory invincibility switch, shown in GAME only with that version |

<a id="two-players"></a>
## 👥 Two players

| Cabinet (GAME > CABINET) | How it plays |
|---|---|
| **Upright** (the default) | Both players share the controls and **take turns**: on player 2's turn, both their controls and player 1's work |
| **Cocktail** | Each player uses only their own controls, as on the original table cabinet, and on player 2's turn the board flips the picture so it faces them |

<a id="changing-version"></a>
## 🔀 Changing version

In **VERSION** you can choose any of the versions you have (see the
[ROMs guide](../roms/README.md)). With the engine, to add one you leave its zip or 7z in the `roms`
folder and open the game again; the first time you choose it there is a short pause while it is
compiled.

```mermaid
flowchart TD
    A["You choose another version"] --> B{"Is a game in progress?"}
    B -->|no| C["The board restarts with the new version"]
    B -->|yes| D["Pending:<br/>WILL SWITCH ON DEATH OR NEW LEVEL"]
    D -->|you lose a life or finish the level| E["The other version starts in the background<br/>and you carry on in the same place"]
    D -->|last life or two-player game| F["The switch happens when the game ends"]
```

- When switching mid-game, your level, checkpoint, lives, score, weapon and earned extra lives are
  restored.
- Choosing the current version again cancels the switch.
- Resetting the board with a switch pending starts the chosen version straight away.

<a id="video"></a>
## 🖥️ Video

**SYSTEM > VIDEO:**

| Option | Values |
|---|---|
| **FORMAT** (F4) | **4:3**, like the arcade monitor, or **16:9**, with 43 extra pixels of scenery on each side |
| **MARGINS** | 16:9 only. **BOARD**: more scenery is shown, but the game is exactly the arcade one. **PLAYABLE**: enemies can be seen coming in the margins and Arthur gets closer to the edges ([what changes](#margins-playable)) |
| **ASPECT** (F2) | **4:3 ARCADE**: the picture stretched as on the arcade screen; **SQUARE PIXELS** |
| **SCANLINES** | NO, SOFT, STRONG |
| **CRT MONITOR** | NO, SOFT, STRONG: slot mask and glow; the scanlines become the beam of a picture tube, thicker where the picture is brighter |
| **CURVATURE** | NO, LOW, MEDIUM, HIGH: the curved glass of a tube |
| **FULLSCREEN** (F11) | |
| **VSYNC** | Syncs the picture to the monitor to avoid tearing. The board runs at 59.637 Hz, so on a 60 Hz monitor a frame is repeated now and then; on 120/144 Hz monitors each frame is shown several times. The game keeps its speed by following the sound |

The window widens or narrows when you switch between 4:3 and 16:9.

### About 16:9

The game only draws each new column of scenery just before it scrolls in. That is why the port reads
the margins from the level map in the ROM, and each frame it checks that the map matches what is on
screen. On fixed screens, or with the prototype (which stores its maps differently), the margins
stay black.

Where a stage starts or ends, the scenery goes on with its own stone, grass or water. With square
pixels the picture is narrower and does not fill a 16:9 screen.

<a id="margins-playable"></a>
### What changes with the PLAYABLE margins

With **BOARD** (or in 4:3) the game is exactly the arcade one. **PLAYABLE** changes it a little to make use
of the sides:

| What | How it is in PLAYABLE |
|---|---|
| **Enemies** | They can be seen coming from the edge of the picture, so some start acting a little earlier |
| **Ground of the margins** | It is kept up to date, and the enemies there walk on it |
| **Arthur** | He gets almost to the edge of the picture, not only to that of the original screen |
| **Camera** | At its left limit it goes back one margin width, so you can reach what you see there (a ladder, for example). It never goes further back than where the stage or checkpoint starts |
| **Stage 2** | The half bush of stage 1 that the arcade let you see at the start, over the water, is gone |
| **Stage 6** | The high floor at the right reaches the wall. On the arcade it falls short and Arthur drops |

> [!NOTE]
> 16:9 shows places the arcade never displayed, so now and then something looks odd: an enemy waiting
> still in a margin, or a Big Man of stage 2 floating away from his floor. That is how the original
> game works, and it has been left alone.

If you go from PLAYABLE to BOARD or 4:3 in the middle of a stage, the scenery already changed stays that way
until you move away and come back.

### About CRT and curvature

With CRT MONITOR or CURVATURE enabled, the picture is generated by the processor at the size of your
screen, using several cores; any computer from recent years can do it easily. It looks best in
fullscreen or large windows.

<a id="sound"></a>
## 🔊 Sound

**SYSTEM > SOUND:** volume, mute, output and quality.

| Option | Values |
|---|---|
| **OUTPUT** | MONO (one speaker, like the board), STEREO (default) or WIDE STEREO |
| **QUALITY** | HIGH (default) resamples from the chips' 20.8 kHz to 48 kHz with a windowed-sinc filter that removes the metallic treble; NORMAL is linear interpolation |

The board has a single speaker. In stereo its 12 voices are spread out: the music uses the 6 FM
voices (melody and bass in the centre, the rest to the sides) and the sound effects use the SSG
voices (one chip slightly to the left, the other slightly to the right).

<a id="recordings"></a>
## ⏺️ Recordings, videos and screenshots

A recording is not a video: it stores **what goes into the board on every frame**. Since the port
does exactly what the board does, feeding it the same input plays the same game again, pixel for
pixel. That is why it takes only a few KB per minute and can be turned into a video later.

```mermaid
flowchart LR
    A["You play"] -->|F9| B["Recording .gnginp<br/>(a few KB)"]
    B -->|F10 or WATCH| C["Player<br/>rewind, jump, pause"]
    C -->|F10| D["You take control"]
    B -->|EXPORT| E["1080p MP4 video"]
```

### Recording and watching

1. **Record** with F9 (or STATES AND RECORDINGS > RECORD). You can start at any moment, and cheats
   used while recording are part of it. F9 again stops it.
2. **Watch the last one** with F10, or pick any in **WATCH**: ◄ ► goes through the recordings,
   newest first, with their version and length.
3. **When it ends** (or F10 stops it), you carry on playing from that point.

The files (`.gnginp`) go to the `grabaciones` folder and can be shared; `gng file.gnginp` plays one.
Resetting the board, loading a state or changing version ends a recording. Games watched from a
recording do not enter the high scores.

While recording or watching, a counter in the top right corner shows the game time and the frame
number (**F**). It is the same when recording and when watching, so "F 4980" (with P to pause on
it) points to the exact moment of a problem.

> [!NOTE]
> Recordings only play on the port version that made them.

### The player

While watching a recording (with the menu closed) the port works as a player:

| Key | Gamepad | Action |
|---|---|---|
| ◄ / ► | D-pad | Speed: REW x8, x4, x2, x1, then x0.5, x1, FFWD x1.5, x2, x4, x8 (no sound outside x1) |
| P | X | Pause; while paused, ◄ / ► go one frame back / forward |
| ▲ / ▼ | D-pad | Jump 10 seconds forward / back |
| G | | Go to a frame (type `4980`) or a time (`1:23`), then Enter |
| F10 | | Take control: you carry on playing from that point |

The current speed, or PAUSE, is shown under the counter. You cannot rewind past the start of the
recording.

### Each recording's info block

Each recording keeps a small info block: the date, the filters in use when it started (16:9 or 4:3,
aspect, scanlines, CRT, curvature) and a summary of the game (cheats used, fast CPU, highest level
reached and score). WATCH shows part of it next to the length:

| Mark | Meaning |
|---|---|
| **N3** | Highest level reached (here, 3) |
| **T** | Cheats were used |
| **R** | The fast CPU was on |

### Exporting to video

**EXPORT** (in STATES AND RECORDINGS) turns the recording picked in WATCH into an MP4: 1080p at
59.637 frames per second, with its sound.

1. Pick the recording in **WATCH**.
2. Choose in **WITH FILTERS** between the filters used when recording and the clean board picture.
3. Press Enter on **EXPORT**. The game pauses with a progress bar (Esc cancels) and goes back to
   where you were when it ends.

Videos go to the `videos` folder, with the game summary in their metadata. Exporting also works from
the console, without opening the window:

```
gng --exportar file.gnginp [output.mp4] [--sin-filtros]
```

> [!TIP]
> **With filters, exporting is much slower and the file is larger.** With CRT and curvature it can
> take as long as the game itself, since every frame is computed at 1080p, and scanlines are a lot
> of fine detail for the encoder. As a guide, a 6-minute game is around 450 MB with filters and
> 230 MB without.

> [!IMPORTANT]
> **ffmpeg** must be installed. Without it the frames (PNG) and the sound (WAV) are saved in a
> folder for you to put together later.

### Screenshots

**Shift+F12** saves a PNG in the `capturas` folder, at the board's own resolution (256×224, or 342×224
in 16:9), without the menu, the panel or the filters. With the menu open, Shift+F12 captures
the screen as it is, menu included, to show an option or report a problem.

> [!NOTE]
> F12 alone and Print Screen also work, but other programs often take them first: with Recomp Launcher,
> F12 is the launcher's own screenshot key and never reaches the game.

All these folders are next to the configuration: `~/.config/gng-recomp` (on Windows,
`%APPDATA%\gng-recomp`).

<a id="high-scores"></a>
## 🏆 High scores

The original game has its own high-score table (the BEST RANKING shown in the demo). It works as on
the arcade machine: it is reset every time the board starts, and if your score is good enough you
enter your initials.

On top of that, the port keeps a **history** that is never cleared: the top 10 of each version. You
don't have to do anything. When a game ends, if your score makes that top 10 it is saved
automatically, with the stage you reached, the date and the initials you entered in the game (or
the last ones you used, if this time you didn't make the game's table).

**Tab > HIGH SCORES** shows them version by version (Left/Right to change, or ALL). If a game was
not "clean" its score carries marks, and it is greyed out if cheats were used:

| Mark | Meaning |
|---|---|
| **T** | Cheats: debug mode (infinite lives, frozen time, god mode, level select), weapon change or loading a save state |
| **R** | Played with the FAST processor (just for information: it is not a cheat) |
| **V** | The version was changed during the game, so the score mixes two versions; it is saved under the one you finished with |

Each game over is recorded as soon as the continue screen appears, so quitting or resetting during
the countdown keeps it. A game is not recorded if you reset the board or quit before that.

The history is stored in `puntuaciones.txt`, in the configuration folder. Each line is **signed**:
if a score is edited by hand or a made-up line is added, the signature no longer matches and the
game ignores it (with a notice in the terminal). Deleting lines is allowed.

> [!NOTE]
> Since the code is public, the signature is not unbreakable; it just means opening the file and
> changing a number is not enough.

<a id="achievements"></a>
## 🏅 Achievements

There are 22, each named after a song: 19 normal ones and 3 extra (➕), which have their own count. When
you get one, a notice comes up on the screen, and **Tab > ACHIEVEMENTS** says what each one asks for and
when you got it. The game itself does not change: the port only looks at the board's memory.

| Achievement | What to do |
|---|---|
| *Stayin' Alive* | Finish level 1 with armour and without losing a life |
| *Iron Man* | Finish any level from the second one on with armour and without losing a life |
| *Firestarter* | Finish a level carrying the torch |
| *Master of Puppets* | Make the clock go past zero |
| *Sharp Dressed Man* | Make a suit of armour fall and pick it up |
| *Pennies from Heaven* | Make a hidden bonus fall |
| *Kiss Me* | Get turned into a frog |
| *Money for Nothing* | Make both hidden bonuses fall in the same game |
| *Psycho Killer* | Kill the nine Big Man of level 2 in one life |
| *I'm Too Sexy* | Finish a level in your underpants |
| *Red Alert* | Kill the Red Arremer of level 1 |
| *The Final Countdown* | Finish a level with less than 10 seconds left |
| *Mambo No. 5* | Carry the five weapons in the same game |
| *Ironic* | Die when the armour has fallen but you have not picked it up |
| *Big Spender* | Spend 15 credits in the same game |
| *Don't You (Forget About Me)* | Reach the end without the shield / cross |
| *Don't Stop Me Now* | Finish the first loop without continuing |
| *Here I Go Again* | Finish the first loop |
| *We Are the Champions* | Finish the second loop |
| *Your Cheatin' Heart* ➕ | Finish both loops using cheats |
| *Too Little Too Late* ➕ | Make the armour of the forest of level 1 fall |
| *If I Were a Rich Man* ➕ | Pick up the 48 coins and bags in one loop |

A loop is the whole game, up to the princess; the second one is the same, but harder.

| Mark | Meaning |
|---|---|
| Green **+** | Unlocked |
| Red **+**, USING CHEATS | Unlocked in a game with cheats or with a loaded state. It does not count until you do it again without them |
| FAST PROCESSOR, VERSION CHANGED | How that game was played. It counts the same |

- Recording a game (F9) changes nothing. Watching a recording, or taking it over with F10, unlocks nothing
  until you start another game.
- They are shared by all versions. The prototype has none, because it has no ending, and with the Italian
  bootleg (`gngblita`) *Master of Puppets* is not possible: its clock is modified.
- They are kept in `logros.txt`, in the settings folder, signed like the high scores.

<a id="records"></a>
### Records

The first line of **ACHIEVEMENTS** opens two tables with your ten best (◄ ► changes table):

| Table | What it keeps |
|---|---|
| *The Winner Takes It All* | Highest score, one for each credit |
| *Born to Run* | Fastest level 1 from start to finish, without losing a life |

Only games without cheats and in normal difficulty or higher get in. They are apart from the
[high scores](#high-scores), which keep every game of each version.

<a id="achievements-launcher"></a>
### With Recomp Launcher

If you play from [Recomp Launcher](INSTALL.md#recomp-launcher) with your account signed in, the launcher
takes care of them: it shows its own notices, and your achievements and leaderboards are on the game's page.
That is why **ACHIEVEMENTS** is not in the game's menu then. `logros.txt` is still kept up to date.

The launcher tells **Ranked** achievements, the ones that count for its leaderboards, from **Casual** ones:

- With cheats or a loaded state, everything is Casual **until you close the game** and open it again, even
  if you turn the cheats off.
- What you got before, or outside the launcher, goes in as Casual. Do it again there and it moves up to Ranked.
- The fast processor and 16:9, with any margins, are Ranked.
- Only the official versions count. With the bootlegs you still have the notices and the page of the game.

<a id="debug-mode"></a>
## 🐞 Debug mode

It is for practising: infinite lives, frozen time, level select, weapon change and save states. It
is off by default, as on the original machine.

1. Turn it on in **GAME > DEBUG MODE**. Only then do these keys work.
2. Turning it off removes any active cheat.

| Key | Action |
|---|---|
| F1 | Debug panel |
| L | Infinite lives |
| T | Freeze the timer |
| G | God mode: enemies and their shots do no harm (water, pits and the timer still do) |
| W | Change weapon during the game |
| + / − (or Page Up / Page Down) | Starting level of the next game (applied after the princess intro) |
| F5 / F7 | Save / load state in the chosen slot (10 per version) |
| F6 / Shift+F6 | Next / previous slot (also in STATES AND RECORDINGS > SLOT, which shows whether it is empty or when it was saved) |

**With a gamepad:** LB infinite lives, RB freeze the timer, LT god mode and RT change weapon
(buttons assigned to a game action do not count). The menu also gets a **DEBUG** page
(Select+Start) with all of these and the starting level, and the save state section of **STATES AND
RECORDINGS**, so everything can be done without a keyboard.

That page also has **FREE CAMERA**, just for curiosity: Arthur can walk back as far as he likes,
without the game's limit. You get to see areas the game never expects to show, and the stage can
break (another palette, the princess vanishing, getting stuck). It is stored in recordings.

In **DEBUG > CONTROLLER BUTTONS**, each action (panel, lives, time, god mode, weapon, save, load) can
be put on any free button or trigger, back buttons included, or on none: press Enter and then the
button; pressing the same button again leaves the action with none.

> [!NOTE]
> Scores from games where any of these were used are marked **T**, and [achievements](#achievements) are
> in red and do not count.

<a id="custom-loading-screen"></a>
## ⏳ Custom loading screen

While the board starts up, you can have your own image in the background, with the loading text, the
version and the progress bar at the bottom, over a darkened strip so they can be read.

1. Put a PNG image at `~/.config/gng-recomp/pantalla_carga.png` (the installer copies it there if
   you tell it to).
2. Any size works: it is scaled to fit without distortion. **256×224** (the arcade screen) is ideal,
   or **342×224** if you play in 16:9, so the image also fills the sides.
3. To go back to the plain loading screen, delete the file.

---

<div align="center">
<sub>[🏠 README](../README.md) · [🚀 Installation](INSTALL.md) · **🎮 Manual** · [💾 ROMs](../roms/README.md) · [🛠️ Development](DEVELOPMENT.md) · [🔌 Hardware](HARDWARE.md)</sub>
</div>
