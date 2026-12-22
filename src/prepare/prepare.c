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

int prep_version_ready(const char *data_dir, const rom_version_t *v) {
    static const char *const files[] = { "maincpu.bin", "audiocpu.bin", "gfx.bin" };
    for (int i = 0; i < 3; i++) {
        char p[700];
        snprintf(p, sizeof p, "%s/%s/%s", data_dir, v->id, files[i]);
        if (!plat_file_exists(p)) return 0;
    }
    return 1;
}

prep_result_t prepare_all(const rom_index_t *ix, const char *data_dir, const char *code_dir, int only_missing,
                          prep_progress_t progress, void *ctx) {
    prep_result_t res = PREP_WRITE_ERROR;
    char dir[600];
    int total = 0, done = 0, complete = 0;
    uint8_t *found = calloc((size_t)rom_nversions, 1);
    rom_regions_t *r = malloc(sizeof *r);
    uint8_t *gfx = malloc(GFX_SIZE);
    if (!found || !r || !gfx) goto end;

    for (int i = 0; i < rom_nversions; i++) {
        const rom_version_t *v = &rom_versions[i];
        if (rom_load(ix, v, NULL, NULL, 0)) continue;
        complete++;
        found[i] = !(only_missing && prep_version_ready(data_dir, v));
        if (found[i]) total += code_dir && !code_done(found, i) ? 2 : 1;
    }
    if (!complete) { res = PREP_NO_ROMS; goto end; }

    for (int i = 0; i < rom_nversions; i++) {
        const rom_version_t *v = &rom_versions[i];
        if (!found[i]) continue;
        if (progress) progress(done, total, v, ctx);
        rom_load(ix, v, r, NULL, 0);
        rom_decode_gfx(r, gfx);
        if (snprintf(dir, sizeof dir, "%s/%s", data_dir, v->id) >= (int)sizeof dir) goto end;
        plat_mkdir(dir);
        if (put_file(dir, "maincpu.bin", r->maincpu, sizeof r->maincpu)
            || put_file(dir, "audiocpu.bin", r->audiocpu, sizeof r->audiocpu)
            || put_file(dir, "gfx.bin", gfx, GFX_SIZE)) goto end;
        done++;
        if (!code_dir || code_done(found, i)) continue;
        if (progress) progress(done, total, v, ctx);
        if (snprintf(dir, sizeof dir, "%s/code_%s", code_dir, v->code) >= (int)sizeof dir) goto end;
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

/* ---- archives and folders ---- */

typedef struct { rom_index_t *ix; const char *dir; int good; arc_bad_t *bad; } scan_t;

static void add_archive(scan_t *s, const char *path) {
    if (!rom_index_add_archive(s->ix, path, s->bad)) s->good++;
    if ((s->bad->damaged || s->bad->unsupported) && !s->bad->name[0]) {
        const char *name = path;
        for (const char *p = path; *p; p++) if (*p == '/' || *p == '\\') name = p + 1;
        snprintf(s->bad->name, sizeof s->bad->name, "%s", name);
    }
}

static void on_file(const char *name, void *ctx) {
    scan_t *s = ctx;
    char path[800];
    if (!archive_name(name)) return;
    if (snprintf(path, sizeof path, "%s/%s", s->dir, name) < (int)sizeof path) add_archive(s, path);
}

int rom_index_add_path(rom_index_t *ix, const char *path, arc_bad_t *bad) {
    scan_t s = { ix, path, 0, bad };
    if (plat_is_dir(path)) plat_list_dir(path, on_file, &s);
    else add_archive(&s, path);
    return s.good;
}
