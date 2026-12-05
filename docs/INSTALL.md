# Installation guide

**[Leer en castellano](INSTALL.es.md)** · [Back to the README](../README.md)

No programming knowledge is needed: it is a handful of commands to copy and
paste into a terminal.

- [Linux](#1-install-the-dependencies)
- [Windows](#windows)
- [macOS](#macos)

## 1. Install the dependencies

Copy the line for your distribution:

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

If your system already uses `sdl2-compat` instead of SDL2, that works too.
These lists are tested on Debian stable, Ubuntu 24.04 and Fedora with
[`tools/probar_distros.sh`](DEVELOPMENT.md#testing-on-other-distributions).

## 2. Get the project

```bash
cd ~
git clone https://github.com/patxetes/gng-recomp.git
cd gng-recomp
```

You can also download the zip from the GitHub page (**Code > Download ZIP**),
unpack it and open a terminal in the folder.

## 3. Add your ROMs

Copy `gngb.zip` (and any other versions you have) into the **`roms/`** folder.
The names of the zip files and of the files inside them do not matter: each
chip is recognised by its CRC.

```bash
cp ~/Downloads/gngb.zip roms/
```

`gngb.zip` is required; everything else is optional. The
[ROMs guide](../roms/README.md) lists the 14 supported versions and which files
each one needs.

## 4. Build

```bash
make -j$(nproc)
```

The first build takes from half a minute to a few minutes, depending on the
computer and on how many versions you added. Later builds only recompile what
changed. If you add more ROMs later, just run `make` again.

## 5. Play

```bash
./build/gng
```

When it starts, the board spends a few seconds testing its memory (just like
the arcade machine); you will see the loading screen meanwhile. The
[user manual](MANUAL.md) explains the controls and the menu.

## 6. Install it (optional)

To have the game in your applications menu like any other program:

```bash
./instalar.sh        # or: make install
```

The installer asks two questions:

1. **Who for:** only you (in `~/.local`, no password needed) or every user of
   the computer (in `/usr/local`, with `sudo`).
2. **A custom loading screen:** the path to a PNG image, or Enter for none
   (see [the manual](MANUAL.md#custom-loading-screen)).

It copies the executable (`gng-recomp`) and the data of the versions you
built, and adds **"Ghosts'n Goblins (recomp)"** to the Games section of the
menu, with its own icon. From then on neither the ROMs nor the project folder
are needed. Run `./instalar.sh` again after rebuilding to update the
installed copy.

To uninstall: `make uninstall`, or the `desinstalar.sh` script the installer
tells you about. Your settings and high scores are kept.

> The installed copy contains the game's code and graphics, taken from your
> ROMs. It is for your own use and must not be shared: anyone who wants to
> play has to build it from their own ROMs.

## Windows

On Windows the game is built with **MSYS2**, a free environment that provides
the same tools as on Linux (gcc, make, Python). The steps are the same as above.

1. **Install MSYS2** from <https://www.msys2.org> (the default folder,
   `C:\msys64`, is fine).
2. Open the **"MSYS2 MINGW64"** terminal from the Start menu (that one, not
   the others) and install the dependencies:
   ```bash
   pacman -S --needed git make mingw-w64-x86_64-gcc mingw-w64-x86_64-python \
       mingw-w64-x86_64-python-numpy mingw-w64-x86_64-python-pillow mingw-w64-x86_64-SDL2
   ```
3. Get the project:
   ```bash
   cd ~
   git clone https://github.com/patxetes/gng-recomp.git
   cd gng-recomp
   ```
   It ends up in `C:\msys64\home\<your user>\gng-recomp`.
4. Copy your ROMs into its **`roms`** folder (with the File Explorer, at the
   path above).
5. Build and play:
   ```bash
   make -j$(nproc)
   ./build/gng.exe
   ```
   This creates `build\gng.exe` with `SDL2.dll` next to it.
6. **Install it (optional):** double-click **`instalar.bat`** in the project
   folder. It installs the game for your user only (no administrator rights)
   in `%LOCALAPPDATA%\Programs\gng-recomp`, adds **"Ghosts'n Goblins
   (recomp)"** to the Start menu (and to the desktop if you want), and
   registers it in **Settings > Apps > Installed apps**, from where it can be
   uninstalled. It can also set a custom loading screen. Run it again after
   rebuilding to update the installed copy.

On Windows, settings, high scores, save states and the custom loading screen
are stored in `%APPDATA%\gng-recomp`.

## macOS

The port has not been tried on a real Mac yet, but nothing in it is specific
to Linux or Windows, so the same steps should work (Apple Silicon or Intel).
If something fails, please open an issue.

1. **Install Apple's command line tools** (compiler, make, git). In the
   Terminal:
   ```bash
   xcode-select --install
   ```
2. **Install Homebrew** from <https://brew.sh> and, with it, the rest:
   ```bash
   brew install sdl2 python numpy pillow
   ```
3. Get the project and copy your ROMs into its **`roms`** folder:
   ```bash
   git clone https://github.com/patxetes/gng-recomp.git
   cd gng-recomp
   ```
4. Build and play:
   ```bash
   make -j$(sysctl -n hw.ncpu)
   ./build/gng
   ```

There is no installer for macOS: play from the project folder with
`./build/gng`. Settings, high scores and save states are stored in
`~/.config/gng-recomp`, as on Linux.

## Where things are stored

| What | Where |
|---|---|
| Settings (Windows: everything in `%APPDATA%\gng-recomp`) | `~/.config/gng-recomp/gng.cfg` |
| High-score history | `~/.config/gng-recomp/puntuaciones.txt` |
| Save states (debug mode) | `~/.config/gng-recomp/estado_<version>.sav` |
| Custom loading screen | `~/.config/gng-recomp/pantalla_carga.png` |
| Installed game data | `~/.local/share/gng-recomp/` (or `/usr/local/share/gng-recomp/`) |

## Troubleshooting

- **"Falta .../maincpu.bin"** (missing data file): the ROM data has not been
  prepared. Check that `gngb.zip` is in `roms/` and run `make -j$(nproc)` again.
- **`make` cannot find `SDL.h` or `sdl2-config`:** SDL2 from step 1 is missing.
- **Python error about `numpy` or `PIL`:** those packages from step 1 are missing.
- **A version does not appear in the menu:** its zip is not in `roms/` or some
  of its chips are missing. Some MAME sets ("split" sets) also need the zip of
  their parent version; see the [ROMs guide](../roms/README.md).
- **No sound:** check that it is not muted (M key) and the volume in
  Tab > SYSTEM > SOUND.
- **The gamepad does not respond:** connect it before starting, or unplug and
  plug it in again; its name is printed in the terminal when it is detected.

When it starts, the program prints its version, the settings file in use,
the game version and the detected gamepads. If you ask for help, include
those lines.
