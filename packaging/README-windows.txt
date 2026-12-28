gng-recomp @VERSION@ - engine for @SYSTEM@

Ghosts'n Goblins (arcade) as a native program. This package has NOTHING of the
game inside: it builds it on your device from your own ROMs.

1. Copy your ROM, in zip or 7z (for example, gngb.7z), to the "roms" folder.
2. Open gng.exe. The first start takes a little longer: it compiles the game.
3. Tab, or Select+Start on the gamepad, opens the menu.

Everything stays in this folder (settings, scores, compiled game). To remove it,
delete the folder. Delete portable.txt before the first start if you prefer your
settings in %APPDATA%\gng-recomp.

With Recomp Launcher (https://recomplauncher.com) none of this is needed: it asks
for your ROM and keeps everything in its own folder.

Windows may warn that the program is not known ("Windows protected your PC"),
because it is not signed: More info > Run anyway.

Source code: https://github.com/patxetes/gng-recomp, GPL v3
Includes SDL (zlib licence, https://github.com/libsdl-org/SDL), TinyCC (LGPL 2.1,
https://github.com/TinyCC/tinycc, revision
@TCC_REV@), the 7z decoder of the
LZMA SDK (public domain, https://www.7-zip.org/sdk.html) and the Recomp
Achievements library (https://github.com/elripalda/RecompAchievements), with
rcheevos and cJSON (MIT). See "licenses".
