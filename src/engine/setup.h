#ifndef GNG_SETUP_H
#define GNG_SETUP_H

/* First-run setup of the engine: from the player's ROMs to a game ready to play */

/* gng --prepare [--data=FOLDER] [--version=SET] [--input=ID:PATH] [PATH...]
   Without a window, asks nothing. PATH is a zip or a folder with zips. With no
   paths it only compiles what is already prepared. Under Recomp Launcher the
   output follows its format ("progress 0.4 text", "wrong-input id reason").
   Returns the exit code. */
int setup_cli(int argc, char **argv);

/* Prepare the zips left in a 'roms' folder, next to the program or in the
   user's data folder, whose versions are not prepared yet. Returns how many
   versions were added. */
int setup_roms_folder(void);

/* The 'roms' folder to tell the player about (created if possible) */
const char *setup_roms_dir(void);

#endif
