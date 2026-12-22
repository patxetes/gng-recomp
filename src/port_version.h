#ifndef GNG_PORT_VERSION_H
#define GNG_PORT_VERSION_H

/* Version of the port and what is new in it (shown at startup) */
#define PORT_VERSION "2026.12.22-3"
/* Only what is new in THIS version (older ones are in the GitHub releases) */
#define PORT_NOTES \
    "Engine: ROMs can be in 7z as well as in zip.\n" \
    "Engine: if a ROM file cannot be used, the message says why.\n" \
    "Engine: works with Recomp Launcher (setup, settings and saves).\n" \
    "Engine: a partial ROM set added later finds the chips of its parent."

/* Project website; the ROM font only has capitals, and GitHub does not mind */
#define PORT_URL "https://github.com/patxetes/gng-recomp"
#define PORT_URL_TEXT "GITHUB.COM/PATXETES/GNG-RECOMP"

#endif
