/*
 * prepare.c - From the player's ROMs to the data and C code of the game.
 *
 * C version of tools/build_versions.py, except for the files that only 'make'
 * needs (build/versions.c and build/versions.mk).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "prepare.h"
#include "strbuf.h"
#include "../platform.h"

static int put_file(const char *dir, const char *name, const uint8_t *data, size_t n) {
    char path[600];
    if (snprintf(path, sizeof path, "%s/%s", dir, name) >= (int)sizeof path) return -1;
    return write_if_changed(path, data, n) < 0 ? -1 : 0;
}

/* recomp_sink_t: 'ctx' is the folder */
static int put_code(void *ctx, const char *name, const char *text, size_t len) {
    char file[80];
    snprintf(file, sizeof file, "%s.c", name);
    return put_file(ctx, file, (const uint8_t *)text, len);
}

/* 1 if an earlier complete version already uses the same code */
static int code_done(const uint8_t *found, int vi) {
    for (int i = 0; i < vi; i++)
        if (found[i] && !strcmp(rom_versions[i].code, rom_versions[vi].code)) return 1;
    return 0;
}

prep_result_t prepare_all(const rom_index_t *ix, const char *outdir, prep_progress_t progress, void *ctx) {
    prep_result_t res = PREP_WRITE_ERROR;
    char dir[512];
    int total = 0, done = 0;
    uint8_t *found = calloc((size_t)rom_nversions, 1);
    rom_regions_t *r = malloc(sizeof *r);
    uint8_t *gfx = malloc(GFX_SIZE);
    if (!found || !r || !gfx) goto end;

    for (int i = 0; i < rom_nversions; i++) {
        found[i] = rom_load(ix, &rom_versions[i], NULL, NULL, 0) == 0;
        if (found[i]) total += code_done(found, i) ? 1 : 2;
    }
    if (!total) { res = PREP_NO_ROMS; goto end; }

    plat_mkdir(outdir);
    if (snprintf(dir, sizeof dir, "%s/data", outdir) >= (int)sizeof dir) goto end;
    plat_mkdir(dir);
    for (int i = 0; i < rom_nversions; i++) {
        const rom_version_t *v = &rom_versions[i];
        if (!found[i]) continue;
        if (progress) progress(done, total, v, ctx);
        rom_load(ix, v, r, NULL, 0);
        rom_decode_gfx(r, gfx);
        if (snprintf(dir, sizeof dir, "%s/data/%s", outdir, v->id) >= (int)sizeof dir) goto end;
        plat_mkdir(dir);
        if (put_file(dir, "maincpu.bin", r->maincpu, sizeof r->maincpu)
            || put_file(dir, "audiocpu.bin", r->audiocpu, sizeof r->audiocpu)
            || put_file(dir, "gfx.bin", gfx, GFX_SIZE)) goto end;
        done++;
        if (code_done(found, i)) continue;
        if (progress) progress(done, total, v, ctx);
        if (snprintf(dir, sizeof dir, "%s/code_%s", outdir, v->code) >= (int)sizeof dir) goto end;
        plat_mkdir(dir);
        if (recomp_generate(r->maincpu, v->code, v->ram_code, v->hooks, put_code, dir, NULL)) goto end;
        done++;
    }
    res = PREP_OK;
end:
    free(gfx);
    free(r);
    free(found);
    return res;
}
