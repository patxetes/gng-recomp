#ifndef GNG_PREPARE_H
#define GNG_PREPARE_H

#include "roms.h"

typedef enum { PREP_OK = 0, PREP_NO_ROMS, PREP_WRITE_ERROR } prep_result_t;

/* Called before each step: 'done' of 'total' steps, and the version or code set
   being worked on. May be NULL. */
typedef void (*prep_progress_t)(int done, int total, const rom_version_t *v, void *ctx);

/* From the player's chips, write what every complete version needs:
     <data_dir>/<version>/maincpu.bin, audiocpu.bin, gfx.bin
     <code_dir>/code_<code>/<code>_code_00..15.c and <code>_dispatch.c
   'code_dir' may be NULL: the engine generates the code by itself. With
   'only_missing', versions whose data is already there are left alone. Files
   that have not changed are not touched. */
prep_result_t prepare_all(const rom_index_t *ix, const char *data_dir, const char *code_dir, int only_missing,
                          prep_progress_t progress, void *ctx);

/* 1 if the data of a version is already in the folder */
int prep_version_ready(const char *data_dir, const rom_version_t *v);

/* Add a zip, or every zip in a folder. Returns how many valid zips were read;
   *bad, if not NULL, how many files were damaged or not a zip */
int rom_index_add_path(rom_index_t *ix, const char *path, int *bad);

#endif
