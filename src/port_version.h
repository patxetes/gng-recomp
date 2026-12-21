#ifndef GNG_PORT_VERSION_H
#define GNG_PORT_VERSION_H

/* Version of the port and what is new in it (shown at startup) */
#define PORT_VERSION "2026.12.21-4"
/* Only what is new in THIS version (older ones are in the GitHub releases) */
#define PORT_NOTES \
    "Engine: the game code never runs from the heap (for systems with SELinux)."

/* Project website; the ROM font only has capitals, and GitHub does not mind */
#define PORT_URL "https://github.com/patxetes/gng-recomp"
#define PORT_URL_TEXT "GITHUB.COM/PATXETES/GNG-RECOMP"

#endif
