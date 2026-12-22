#ifndef GNG_ROMS_H
#define GNG_ROMS_H

#include <stddef.h>
#include <stdint.h>
#include "archive.h"
#include "recomp.h"

/* The chips of the board, with the names of the gngb set (the base of the port) */
typedef enum {
    GG4, GG3, GG5, GG2, GG1, GG11, GG10, GG9, GG8, GG7, GG6,
    GG17, GG16, GG15, GG14, GG13, GG12, PROM_VIDEO, PROM_PRIO, NCHIPS
} chip_t;

typedef struct { uint32_t crc; int size; } chip_part_t;

/* What a version changes in a chip. It may be split into two smaller ones
   (bootlegs do that); nparts 0 = the version does not have that chip. */
typedef struct { chip_t chip; int nparts; chip_part_t part[2]; } chip_patch_t;

#define NO_RAM_CODE (-1)

typedef struct {
    const char *id;             /* MAME set name */
    const char *name, *desc;    /* menu name and help line */
    const char *code;           /* set of generated code: versions with the same program share it */
    int ram_code;               /* source (bank 3) of the routine copied to RAM, or NO_RAM_CODE */
    int cross;                  /* 1: weapon 3 is the cross instead of the shield */
    int invincible;             /* 1: it has the invincibility switch (DSW2 bit 7) */
    int hw;                     /* HW_GNG or HW_DIAMRUN (version.h) */
    int hidden;                 /* 1: not shown in the version list */
    recomp_hook_t hooks[RECOMP_MAX_HOOKS];
    int npatches;
    chip_patch_t patches[NCHIPS];
} rom_version_t;

extern const rom_version_t rom_versions[];      /* versions.c */
extern const int rom_nversions;

/* Memory regions, laid out as in MAME */
#define MAINCPU_SIZE 0x18000
#define AUDIOCPU_SIZE 0x8000
#define GFX_SIZE (1024 * 8 * 8 + 1024 * 16 * 16 + 1024 * 16 * 16)
typedef struct {
    uint8_t maincpu[MAINCPU_SIZE];
    uint8_t audiocpu[AUDIOCPU_SIZE];
    uint8_t chars[0x4000], tiles[0x18000], sprites[0x20000];
} rom_regions_t;

/* Every chip found in the player's files. Start with {0}. */
typedef struct {
    struct rom_file { uint32_t crc; size_t size; uint8_t *data; } *files;
    int n, cap, failed;
} rom_index_t;

/* Add the chips of a zip or 7z. Names do not matter, they are recognised by CRC.
   Returns -1 if it cannot be opened; what cannot be read is added to *bad */
int rom_index_add_archive(rom_index_t *ix, const char *path, arc_bad_t *bad);
void rom_index_free(rom_index_t *ix);

/* Keep the chips of the game in a folder, and add back the ones kept there. With
   them, a partial set added later finds the chips of its parent */
int rom_index_save(const rom_index_t *ix, const char *dir);     /* 0 if fine */
void rom_index_load(rom_index_t *ix, const char *dir);

/* 1 if all the chips that make this version different are there, even if the ones
   it shares with the others are not: a partial set without its parent */
int rom_has_own_chips(const rom_index_t *ix, const rom_version_t *v);

/* Build the regions of a version. Returns the number of missing chips (0 = complete),
   and lists them in 'missing', separated by commas. 'out' may be NULL to only check. */
int rom_load(const rom_index_t *ix, const rom_version_t *v, rom_regions_t *out,
             char *missing, size_t missing_size);

/* Decode characters, tiles and sprites to one byte per pixel (the gfx.bin file) */
void rom_decode_gfx(const rom_regions_t *r, uint8_t out[GFX_SIZE]);

const char *chip_name(chip_t c);

#endif
