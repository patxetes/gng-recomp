<div align="center">

# 🚀 Installation guide

**From your ROMs to a working game, in a few commands**

<sub>[🏠 README](../README.md) · **🚀 Installation** · [🎮 Manual](MANUAL.md) · [💾 ROMs](../roms/README.md) · [🛠️ Development](DEVELOPMENT.md) · [🔌 Hardware](HARDWARE.md) · [Leer en castellano](INSTALL.es.md)</sub>

</div>

No programming knowledge is needed: it is a handful of commands to copy and paste into a terminal.
The game is **built on your computer from your ROMs**, because the resulting program contains the game
and cannot be distributed.

**The easy way is the [engine package](#engine-package)**, which needs nothing installed: it has nothing
of the game inside and builds it by itself from your ROMs. There are packages for Linux (x64 and ARM64)
and Windows (x64). The rest of this guide is for building the port yourself.

```mermaid
flowchart LR
    A["1. Dependencies"] --> B["2. Project"]
    B --> C["3. ROMs in roms/"]
    C --> D["4. make"]
    D --> E["5. Play"]
    E -.->|optional| F["6. Install"]
```

- [🐧 Linux](#linux)
- [🪟 Windows](#windows)
- [🍎 macOS](#macos)
- [⚙️ Engine package](#engine-package), also [with Recomp Launcher](#recomp-launcher)
- [📁 Where things are stored](#where-things-are-stored)
- [🆘 Troubleshooting](#troubleshooting)

<a id="linux"></a>
## 🐧 Linux

<a id="1-install-the-dependencies"></a>
### 1. Install the dependencies

The game is built with a C compiler and `make`. The tools that prepare the ROM data are written in
Python (with NumPy and Pillow), and the window and sound use SDL2. Copy the line for your
distribution:

**Arch, EndeavourOS, Manjaro**
```bash
sudo pacman -S --needed base-devel git python python-numpy python-pillow sdl2
```

**Debian, Ubuntu, Linux Mint**
```bash
sudo apt install build-essential git python3 python3-numpy python3-pil libsdl2-dev
```

**Fedora**
```bash
sudo dnf install gcc make git python3 python3-numpy python3-pillow SDL2-devel
```

If your system uses `sdl2-compat` instead of SDL2, that works too. These lists are tested on Debian
stable, Ubuntu 24.04 and Fedora with
[`tools/probar_distros.sh`](DEVELOPMENT.md#testing-on-other-distributions).

> [!TIP]
> To **export recordings to video** you also need **ffmpeg** (the package is called `ffmpeg` on
> all three distributions). The game works without it.

### 2. Get the project

```bash
cd ~
git clone https://github.com/patxetes/gng-recomp.git
cd gng-recomp
```

You can also download the zip from the GitHub page (**Code > Download ZIP**), unpack it and open a
terminal in the folder.

### 3. Add your ROMs

Copy `gngb.zip` (and any other versions you have) into the **`roms/`** folder. The names of the zip
files and of the files inside them do not matter: each chip is recognised by its CRC. Building the
game needs them **in zip**; only the [engine](#engine-package) also reads 7z.

```bash
cp ~/Downloads/gngb.zip roms/
```

> [!IMPORTANT]
> **`gngb.zip` is required**; everything else is optional. The [ROMs guide](../roms/README.md)
> lists the 14 supported versions and which files each one needs.

### 4. Build

```bash
make -j$(nproc)
```

This step recognises your ROMs, translates the game's code to C and compiles it. The first time it
takes from half a minute to a few minutes, depending on the computer and on how many versions you
added. After that only what changed is rebuilt: if you add more ROMs later, just run `make` again.

### 5. Play

```bash
./build/gng
```

When it starts, the board spends a few seconds testing its memory (just like the arcade machine);
you will see the loading screen meanwhile. The [user manual](MANUAL.md) explains the controls and
the menu.

### 6. Install it (optional)

This puts the game in your applications menu like any other program, so you can delete the project
folder:

```bash
./instalar.sh        # or: make install
```

The installer asks two questions:

1. **Who for:** only you (in `~/.local`, no password needed) or every user of the computer (in
   `/usr/local`, with `sudo`).
2. **A custom loading screen:** the path to a PNG image, or Enter for none (see
   [the manual](MANUAL.md#custom-loading-screen)).

It copies the executable (`gng-recomp`) and the data of the versions you built, and adds
**"Ghosts'n Goblins (recomp)"** to the Games section of the menu, with its own icon. From then on
neither the ROMs nor the project folder are needed. After rebuilding, run `./instalar.sh` again to
update the installed copy.

To uninstall: `make uninstall`, or the `desinstalar.sh` script the installer tells you about. Your
settings and high scores are kept.

> [!CAUTION]
> The installed copy contains the game's code and graphics, taken from your ROMs. It is for your
> own use and **must not be shared**: anyone who wants to play has to build it from their own ROMs.

<a id="windows"></a>
## 🪟 Windows

On Windows the game is built with **MSYS2**, a free environment that provides the same tools as on
Linux (gcc, make, Python). That is why the steps are almost the same.

1. **Install MSYS2** from <https://www.msys2.org>. The default folder, `C:\msys64`, is fine.
2. **Open the "MSYS2 MINGW64" terminal** from the Start menu (that one, not the others: it is the
   one that builds 64-bit Windows programs) and install the dependencies:
   ```bash
   pacman -S --needed git make mingw-w64-x86_64-gcc mingw-w64-x86_64-python \
       mingw-w64-x86_64-python-numpy mingw-w64-x86_64-python-pillow mingw-w64-x86_64-SDL2
   ```
3. **Get the project:**
   ```bash
   cd ~
   git clone https://github.com/patxetes/gng-recomp.git
   cd gng-recomp
   ```
   It ends up in `C:\msys64\home\<your user>\gng-recomp`.
4. **Copy your ROMs** into its **`roms`** folder with the File Explorer, at that path.
5. **Build and play:**
   ```bash
   make -j$(nproc)
   ./build/gng.exe
   ```
   This creates `build\gng.exe` with `SDL2.dll` next to it.
6. **Install it (optional):** double-click **`instalar.bat`** in the project folder.
   - It installs the game for your user only, without administrator rights, in
     `%LOCALAPPDATA%\Programs\gng-recomp`.
   - It adds **"Ghosts'n Goblins (recomp)"** to the Start menu (and to the desktop if you want).
   - It registers it in **Settings > Apps > Installed apps**, from where it can be uninstalled.
   - It can also set a custom loading screen.

   Run it again after rebuilding to update the installed copy.

On Windows, settings, high scores, achievements, save states, recordings and the custom loading screen are stored
in `%APPDATA%\gng-recomp`.

<a id="macos"></a>
## 🍎 macOS

> [!WARNING]
> **The port has not been tried on a real Mac yet.** Nothing in it is specific to Linux or Windows,
> so the same steps should work (Apple Silicon or Intel). If something fails, please open an issue.

1. **Install Apple's command line tools** (compiler, make, git). In the Terminal:
   ```bash
   xcode-select --install
   ```
2. **Install Homebrew** from <https://brew.sh> and, with it, the rest:
   ```bash
   brew install sdl2 python numpy pillow
   ```
3. **Get the project** and copy your ROMs into its **`roms`** folder:
   ```bash
   git clone https://github.com/patxetes/gng-recomp.git
   cd gng-recomp
   ```
4. **Build and play:**
   ```bash
   make -j$(sysctl -n hw.ncpu)
   ./build/gng
   ```

There is no installer for macOS: play from the project folder with `./build/gng`. Settings and the
rest go to `~/.config/gng-recomp`, as on Linux.

<a id="engine-package"></a>
## ⚙️ Engine package

This is the port without the game. It has a small C compiler inside, so it builds the game from your
ROMs the first time you open it, with nothing to install.

> [!NOTE]
> There are packages for **Linux x64** (ordinary PCs), **Linux ARM64** (tried on a handheld console with
> ArmadaOS) and **Windows x64**. If something fails on your system, please open an issue.

1. **Download** `gng-recomp-<version>-Linux-x64.tar.gz` (or `-Linux-arm64`) from the
   [releases page](https://github.com/patxetes/gng-recomp/releases) and unpack it:
   ```bash
   tar xf gng-recomp-*-Linux-x64.tar.gz
   cd gng-recomp-*-Linux-x64
   ```
2. **Copy your ROMs, in zip or 7z,** into its **`roms`** folder, without unpacking them (7z needs
   version 2026.12.22-3 or later). Any complete set works; partial ("split") sets also need their
   parent set.
3. **Play:**
   ```bash
   ./gng
   ```
   The first start takes a little longer, because it compiles the game.

On **Windows** it is the same with `gng-recomp-<version>-Windows-x64.zip`: unpack it, leave your ROMs in
`roms` and open `gng.exe`. Windows may warn that it does not know the program, because it is not signed:
**More info > Run anyway**.

| Good to know | |
|---|---|
| 💿 **More versions** | Leave more sets in `roms` and open it again: they appear in the menu. Each version is compiled the first time you choose it |
| 🗑️ **The ROMs** | They are only needed once. After the first start with them, you can delete them |
| 📁 **Everything in one folder** | The package brings `portable.txt`, so settings, scores and the compiled game stay in that folder. Delete that file before the first start to use the [usual folders](#where-things-are-stored) |
| 📋 **Requirements** | Windows 10 or later, or Linux with glibc 2.34 or later (Ubuntu 22.04, Fedora 35 or newer). SDL2 is included |
| 💾 **Space** | About 50 MB for each different program you play (70 MB on ARM64) |

> [!CAUTION]
> The engine can be shared, but **once it has prepared your ROMs, its `data` folder contains the
> game**. Do not share a folder you have already used.

<a id="recomp-launcher"></a>
### 🕹️ With Recomp Launcher

The package also works with [Recomp Launcher](https://recomplauncher.com): it asks for your ROM set,
builds the game and shows its main settings on the game's page.

1. **Install it** from [its catalog page](https://recomplauncher.com/game/gng-recomp), or by searching for
   it in the launcher.
2. **Choose your ROM set** (zip or 7z). If you have `gngb`, it is the best one to start with: it is complete.
3. **Another set, if you like:** the next step is optional. It is for adding one more version or, if the
   first set is a partial ("split") one, the `gngb` or `gng` set it needs.
4. Finish setting it up and press **Play**.

Everything is kept in the `recompdata` folder, inside the game's one. To add more versions, press
**Add More Versions** on the game's page and leave their files in the folder that opens. If the launcher
is in Big Picture mode, the game starts in full screen.

- **Partial sets:** if you have already given the parent (`gngb` or `gng`), adding the partial one is
  enough. If chips are missing, a message says so when the game starts.
- **Achievements:** with your launcher account signed in, they show in the launcher
  ([how they work](MANUAL.md#achievements-launcher)).
- **Cover:** right-click the game in the Library and choose **Edit Name and Artwork…**
- **Language:** the names of the settings are in English in the launcher, which has no translations for
  them. The game's own menu is in your language.

To build the engine yourself, see the [development documentation](DEVELOPMENT.md#engine).

<a id="where-things-are-stored"></a>
## 📁 Where things are stored

On Linux and macOS everything of yours goes in `~/.config/gng-recomp`; on Windows, in
`%APPDATA%\gng-recomp`.

| What | Where (inside that folder) |
|---|---|
| ⚙️ Settings | `gng.cfg` |
| 🏆 High-score history | `puntuaciones.txt` |
| 🏅 Achievements and records | `logros.txt` |
| 💾 Save states (debug mode) | `estado_<version>.sav` (slot 0) and `estado_<version>_<slot>.sav` |
| ⏺️ Recordings | `grabaciones/` |
| 📸 Screenshots | `capturas/` |
| 🎬 Exported videos | `videos/` |
| ⏳ Custom loading screen | `pantalla_carga.png` |

The installed game data goes elsewhere: `~/.local/share/gng-recomp/` (or
`/usr/local/share/gng-recomp/` if you installed it for everyone). The engine without `portable.txt`
also uses `~/.local/share/gng-recomp/` (`%LOCALAPPDATA%\gng-recomp` on Windows): `data/` for the game
data and `data/code/` for the compiled code. You can delete `data/code/` at any time; it is made
again when needed.

<a id="portable-mode"></a>
### 🎒 Portable mode

If you want everything in a single folder (to carry it on a USB stick, for example), create an
empty file called **`portable.txt`** next to the executable (`gng` or `gng.exe`). With it, settings,
high scores, achievements, save states, recordings, screenshots and videos are stored in that same folder instead
of the ones above. At start-up the terminal shows which settings file is in use.

> [!TIP]
> To take the built game with you, copy the whole `build/` folder (the executable and its `data`
> folder), copy the project's `lang/` folder into it (otherwise the menu is only available in English) and
> create `portable.txt`. Remember that it contains the game: it is for you only.

<a id="troubleshooting"></a>
## 🆘 Troubleshooting

| Symptom | What is wrong and what to do |
|---|---|
| **".../maincpu.bin is missing"** | The ROM data has not been prepared. Check that `gngb.zip` is in `roms/` and run `make -j$(nproc)` again |
| **"The game is missing"** (engine) | There are no prepared ROMs yet. Copy your zip or 7z to the folder shown in the message and open the program again. If there was already a file there, the message also says what is wrong with it |
| **"...a password or a compression method that cannot be read"** (engine) | Unpack the file and save it again as a normal zip or 7z, without a password. In 7z it reads LZMA, LZMA2 and PPMd; in zip, Deflate |
| **A set "has N chips missing"** (engine) | It is a partial set: add its parent (`gngb` or `gng`) too. It is only needed once: the engine keeps the chips |
| **`make` cannot find `SDL.h` or `sdl2-config`** | SDL2 from step 1 is missing |
| **Python error about `numpy` or `PIL`** | Those packages from step 1 are missing |
| **A version does not appear in the menu** | Its zip is not in `roms/` or some of its chips are missing. Some MAME sets ("split" sets) also need the zip of their parent version; see the [ROMs guide](../roms/README.md) |
| **No sound** | Check that it is not muted (M key) and the volume in Tab > SYSTEM > SOUND |
| **The gamepad does not respond** | Connect it before starting, or unplug it and plug it in again; its name is printed in the terminal when it is detected |

> [!TIP]
> When it starts, the program prints its version, the settings file in use, the game version and
> the detected gamepads. If you ask for help, include those lines.

---

<div align="center">
<sub>[🏠 README](../README.md) · **🚀 Installation** · [🎮 Manual](MANUAL.md) · [💾 ROMs](../roms/README.md) · [🛠️ Development](DEVELOPMENT.md) · [🔌 Hardware](HARDWARE.md)</sub>
</div>
