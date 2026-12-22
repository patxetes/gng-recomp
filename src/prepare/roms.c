/*
 * roms.c - Finds the chips by CRC, lays them out in memory and decodes the graphics.
 *
 * C version of tools/gng_rom.py and tools/extract_gfx.py.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "roms.h"
#include "strbuf.h"
#include "zip.h"
#include "../platform.h"

enum { R_NONE, R_MAIN, R_AUDIO, R_CHARS, R_TILES, R_SPRITES };

/* The base set (gngb in MAME 0.289) and where each chip goes */
static const struct { const char *name; int size; uint32_t crc; int region; uint32_t offset; } base[NCHIPS] = {
    [GG4]  = { "gg4.bin",  0x4000, 0x66606beb, R_MAIN, 0x04000 },
    [GG3]  = { "gg3.bin",  0x8000, 0x9e01c65e, R_MAIN, 0x08000 },
    [GG5]  = { "gg5.bin",  0x8000, 0xd6397b2b, R_MAIN, 0x10000 },      /* bank pages 0-3 */
    [GG2]  = { "gg2.bin",  0x8000, 0x615f5b6f, R_AUDIO, 0 },
    [GG1]  = { "gg1.bin",  0x4000, 0xecfccf07, R_CHARS, 0 },
    [GG11] = { "gg11.bin", 0x4000, 0xddd56fa9, R_TILES, 0x00000 },
    [GG10] = { "gg10.bin", 0x4000, 0x7302529d, R_TILES, 0x04000 },
    [GG9]  = { "gg9.bin",  0x4000, 0x20035bda, R_TILES, 0x08000 },
    [GG8]  = { "gg8.bin",  0x4000, 0xf12ba271, R_TILES, 0x0c000 },
    [GG7]  = { "gg7.bin",  0x4000, 0xe525207d, R_TILES, 0x10000 },
    [GG6]  = { "gg6.bin",  0x4000, 0x2d77e9b2, R_TILES, 0x14000 },
    [GG17] = { "gg17.bin", 0x4000, 0x93e50a8f, R_SPRITES, 0x00000 },
    [GG16] = { "gg16.bin", 0x4000, 0x06d7e5ca, R_SPRITES, 0x04000 },
    [GG15] = { "gg15.bin", 0x4000, 0xbc1fe02d, R_SPRITES, 0x08000 },
    [GG14] = { "gg14.bin", 0x4000, 0x6aaf12f9, R_SPRITES, 0x10000 },
    [GG13] = { "gg13.bin", 0x4000, 0xe80c3fca, R_SPRITES, 0x14000 },
    [GG12] = { "gg12.bin", 0x4000, 0x7780a925, R_SPRITES, 0x18000 },
    /* The port does not use the PROMs, but they are part of the set */
    [PROM_VIDEO] = { "tbp24s10.14k", 0x100, 0x0eaf5158, R_NONE, 0 },
    [PROM_PRIO]  = { "63s141.2e",    0x100, 0x4a1285a4, R_NONE, 0 },
};

const char *chip_name(chip_t c) { return base[c].name; }

/* ---- index ---- */

static void index_add(rom_index_t *ix, const uint8_t *data, size_t n) {
    uint32_t crc = zip_crc32(data, n);
    for (int i = 0; i < ix->n; i++)
        if (ix->files[i].crc == crc && ix->files[i].size == n) return;
    if (ix->n == ix->cap) {
        int cap = ix->cap ? ix->cap * 2 : 64;
        struct rom_file *f = realloc(ix->files, (size_t)cap * sizeof *f);
        if (!f) { ix->failed = 1; return; }
        ix->files = f;
        ix->cap = cap;
    }
    uint8_t *copy = malloc(n);
    if (!copy) { ix->failed = 1; return; }
    memcpy(copy, data, n);
    ix->files[ix->n++] = (struct rom_file){ crc, n, copy };
}

static void add_file(const uint8_t *data, size_t n, void *ctx) {
    index_add(ctx, data, n);
    /* Some boards use 32 KB chips with two 16 KB ones inside (gnga) */
    if (n == 0x8000) {
        index_add(ctx, data, 0x4000);
        index_add(ctx, data + 0x4000, 0x4000);
    }
}

int rom_index_add_archive(rom_index_t *ix, const char *path, arc_bad_t *bad) {
    int r = archive_each(path, 0x8000, add_file, ix, bad);
    return r < 0 || ix->failed ? -1 : 0;
}

void rom_index_free(rom_index_t *ix) {
    for (int i = 0; i < ix->n; i++) free(ix->files[i].data);
    free(ix->files);
    memset(ix, 0, sizeof *ix);
}

/* ---- chips kept on disk ---- */

static const struct rom_file *find_chip(const rom_index_t *ix, uint32_t crc, int size) {
    for (int i = 0; i < ix->n; i++)
        if (ix->files[i].crc == crc && ix->files[i].size == (size_t)size) return &ix->files[i];
    return NULL;
}

static int known_chip(uint32_t crc, size_t size) {
    for (int c = 0; c < NCHIPS; c++) if (base[c].crc == crc && (size_t)base[c].size == size) return 1;
    for (int i = 0; i < rom_nversions; i++)
        for (int p = 0; p < rom_versions[i].npatches; p++)
            for (int k = 0; k < rom_versions[i].patches[p].nparts; k++) {
                const chip_part_t *t = &rom_versions[i].patches[p].part[k];
                if (t->crc == crc && (size_t)t->size == size) return 1;
            }
    return 0;
}

int rom_index_save(const rom_index_t *ix, const char *dir) {
    char p[700];
    int err = 0;
    plat_mkdir(dir);
    for (int i = 0; i < ix->n; i++) {
        const struct rom_file *f = &ix->files[i];
        if (!known_chip(f->crc, f->size)) continue;
        if (snprintf(p, sizeof p, "%s/%08x.bin", dir, (unsigned)f->crc) >= (int)sizeof p
            || write_if_changed(p, f->data, f->size) < 0) err = -1;
    }
    return err;
}

typedef struct { rom_index_t *ix; const char *dir; } keep_t;

static void load_kept(const char *name, void *ctx) {
    keep_t *k = ctx;
    char p[700];
    static uint8_t buf[0x8000 + 1];
    char *end;
    if (strlen(name) != 12 || strcmp(name + 8, ".bin")) return;
    const unsigned long crc = strtoul(name, &end, 16);
    if (end != name + 8 || snprintf(p, sizeof p, "%s/%s", k->dir, name) >= (int)sizeof p) return;
    FILE *f = fopen(p, "rb");
    if (!f) return;
    const size_t n = fread(buf, 1, sizeof buf, f);
    fclose(f);
    /* only if it is still what its name says */
    if (n && n < sizeof buf && zip_crc32(buf, n) == crc && known_chip((uint32_t)crc, n)) index_add(k->ix, buf, n);
}

void rom_index_load(rom_index_t *ix, const char *dir) {
    keep_t k = { ix, dir };
    if (plat_is_dir(dir)) plat_list_dir(dir, load_kept, &k);
}

int rom_has_own_chips(const rom_index_t *ix, const rom_version_t *v) {
    int n = 0;
    for (int p = 0; p < v->npatches; p++)
        for (int k = 0; k < v->patches[p].nparts; k++, n++)
            if (!find_chip(ix, v->patches[p].part[k].crc, v->patches[p].part[k].size)) return 0;
    return n > 0;
}

/* ---- regions ---- */

static uint8_t *region_ptr(rom_regions_t *r, int region) {
    switch (region) {
    case R_MAIN: return r->maincpu;
    case R_AUDIO: return r->audiocpu;
    case R_CHARS: return r->chars;
    case R_TILES: return r->tiles;
    case R_SPRITES: return r->sprites;
    }
    return NULL;
}

int rom_load(const rom_index_t *ix, const rom_version_t *v, rom_regions_t *out,
             char *missing, size_t missing_size) {
    int nmissing = 0;
    size_t ml = 0;
    if (missing_size) missing[0] = 0;
    if (out) {
        memset(out, 0, sizeof *out);
        memset(out->sprites, 0xFF, sizeof out->sprites);    /* gaps: 0xff = transparent */
    }
    for (int c = 0; c < NCHIPS; c++) {
        chip_patch_t p = { (chip_t)c, 1, { { base[c].crc, base[c].size } } };
        for (int i = 0; i < v->npatches; i++) if ((int)v->patches[i].chip == c) p = v->patches[i];
        uint32_t off = base[c].offset;
        for (int k = 0; k < p.nparts; k++) {
            const struct rom_file *f = find_chip(ix, p.part[k].crc, p.part[k].size);
            if (!f) {
                int n = ml < missing_size ? snprintf(missing + ml, missing_size - ml, "%s%s (crc %08x)",
                                    nmissing ? ", " : "", base[c].name, (unsigned)p.part[k].crc) : 0;
                ml += n > 0 ? (size_t)n : 0;
                nmissing++;
                break;
            }
            uint8_t *dst = out ? region_ptr(out, base[c].region) : NULL;
            if (dst) memcpy(dst + off, f->data, f->size);
            off += (uint32_t)f->size;
        }
    }
    return nmissing;
}

/* ---- graphics ---- */

/* MAME's gfx_layout: each pixel takes one bit from each plane. All offsets are
   in bits; bit 0 is the most significant one of byte 0. */
static uint8_t *decode_gfx(const uint8_t *rom, int count, int size, int nplanes, const uint32_t *planes,
                           const uint32_t *xoffs, uint32_t row_inc, uint32_t char_inc, uint8_t *out) {
    for (int i = 0; i < count; i++)
        for (int y = 0; y < size; y++)
            for (int x = 0; x < size; x++) {
                uint32_t pos = (uint32_t)i * char_inc + (uint32_t)y * row_inc + xoffs[x];
                unsigned v = 0;
                for (int p = 0; p < nplanes; p++) {
                    uint32_t b = pos + planes[p];
                    v = v << 1 | (rom[b >> 3] >> (7 - (b & 7)) & 1u);
                }
                *out++ = (uint8_t)v;
            }
    return out;
}

void rom_decode_gfx(const rom_regions_t *r, uint8_t out[GFX_SIZE]) {
    static const uint32_t char_planes[] = { 4, 0 };
    static const uint32_t char_x[] = { 0, 1, 2, 3, 8, 9, 10, 11 };
    static const uint32_t tile_planes[] = { 0x10000 * 8, 0x8000 * 8, 0 };
    static const uint32_t tile_x[] = { 0, 1, 2, 3, 4, 5, 6, 7, 128, 129, 130, 131, 132, 133, 134, 135 };
    static const uint32_t spr_planes[] = { 0x10000 * 8 + 4, 0x10000 * 8, 4, 0 };
    static const uint32_t spr_x[] = { 0, 1, 2, 3, 8, 9, 10, 11, 256, 257, 258, 259, 264, 265, 266, 267 };
    out = decode_gfx(r->chars, 1024, 8, 2, char_planes, char_x, 16, 128, out);
    out = decode_gfx(r->tiles, 1024, 16, 3, tile_planes, tile_x, 8, 256, out);
    decode_gfx(r->sprites, 1024, 16, 4, spr_planes, spr_x, 16, 512, out);
}
