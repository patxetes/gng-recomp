#ifndef GNG_SETUP_H
#define GNG_SETUP_H

/* First-run setup of the engine: from the player's ROMs to a game ready to play */

/* gng --prepare [--data=FOLDER] [--version=SET] [--input=ID:PATH] [PATH...]
   Without a window, asks nothing. PATH is a zip, a 7z or a folder with them. With no
   paths it only compiles what is already prepared. Under Recomp Launcher the
   output follows its format ("progress 0.4 text", "wrong-input id reason").
   Returns the exit code. */
int setup_cli(int argc, char **argv);

/* Prepare the zip and 7z files left in a 'roms' folder, next to the program or in the
   user's data folder, whose versions are not prepared yet. Returns how many
   versions were added. */
int setup_roms_folder(void);

/* Why the last setup_roms_folder() found no game, or "" if the folders were empty */
const char *setup_problem(void);
/* About a file in those folders that could not be used although there is a game, or "" */
const char *setup_notice(void);

/* The 'roms' folder to tell the player about (created if possible) */
const char *setup_roms_dir(void);

#endif
