#ifndef GNG_PREPARE_H
#define GNG_PREPARE_H

#include "roms.h"

typedef enum { PREP_OK = 0, PREP_NO_ROMS, PREP_WRITE_ERROR } prep_result_t;

/* Called before each step: 'done' of 'total' steps, and the version or code set
   being worked on. May be NULL. */
typedef void (*prep_progress_t)(int done, int total, const rom_version_t *v, void *ctx);

/* From the player's chips, write everything the game needs into 'outdir':
     data/<version>/maincpu.bin, audiocpu.bin, gfx.bin
     code_<code>/<code>_code_00..15.c and <code>_dispatch.c
   for every complete version. Files that have not changed are not touched. */
prep_result_t prepare_all(const rom_index_t *ix, const char *outdir, prep_progress_t progress, void *ctx);

#endif
