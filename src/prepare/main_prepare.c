/*
 * main_prepare.c - Command line front end of the preparation step.
 *
 *     build/gng_prepare OUTDIR ZIP_OR_FOLDER...
 *     build/gng_prepare --table      (version table, for tools/check_prepare.py)
 *
 * 'make' does not use it yet: it still runs the Python tools.
 */
#include <stdio.h>
#include <string.h>
#include "prepare.h"
#include "../platform.h"
#include "../version.h"

typedef struct { rom_index_t ix; const char *dir; int errors; } scan_t;

static void add_zip(scan_t *s, const char *path) {
    int bad = 0;
    if (rom_index_add_zip(&s->ix, path, &bad)) {
        fprintf(stderr, "  aviso: %s no es un zip válido\n", path);
        s->errors++;
    } else if (bad) {
        fprintf(stderr, "  aviso: %s tiene %d ficheros dañados\n", path, bad);
    }
}

static int ends_zip(const char *s) {
    size_t n = strlen(s);
    return n >= 4 && s[n - 4] == '.' && (s[n - 3] | 32) == 'z' && (s[n - 2] | 32) == 'i' && (s[n - 1] | 32) == 'p';
}

static void on_file(const char *name, void *ctx) {
    scan_t *s = ctx;
    char path[600];
    if (!ends_zip(name)) return;
    if (snprintf(path, sizeof path, "%s/%s", s->dir, name) < (int)sizeof path) add_zip(s, path);
}

static void on_progress(int done, int total, const rom_version_t *v, void *ctx) {
    (void)ctx;
    /* the hidden game is prepared like the rest, but nothing is said about it */
    if (v->hw == HW_GNG) printf("  %2d/%d  %s\n", done + 1, total, v->id);
}

static void print_table(void) {
    for (int i = 0; i < rom_nversions; i++) {
        const rom_version_t *v = &rom_versions[i];
        printf("%s|%s|%s|%s|%d|%d|%d|%d|%d", v->id, v->name, v->desc, v->code, v->ram_code,
               v->cross, v->invincible, v->hw, v->hidden);
        for (int h = 0; h < RECOMP_MAX_HOOKS; h++)
            if (v->hooks[h].id)
                printf("|hook %04x %04x %d", (unsigned)v->hooks[h].addr, (unsigned)v->hooks[h].dest, v->hooks[h].id);
        for (int p = 0; p < v->npatches; p++) {
            printf("|chip %s", chip_name(v->patches[p].chip));
            for (int k = 0; k < v->patches[p].nparts; k++)
                printf(" %08x:%x", (unsigned)v->patches[p].part[k].crc, (unsigned)v->patches[p].part[k].size);
        }
        printf("\n");
    }
}

int main(int argc, char **argv) {
    if (argc == 2 && !strcmp(argv[1], "--table")) { print_table(); return 0; }
    if (argc < 3) {
        fprintf(stderr, "Uso: %s CARPETA_DE_SALIDA ZIP_O_CARPETA...\n", argv[0]);
        return 2;
    }
    scan_t s = {0};
    for (int i = 2; i < argc; i++) {
        s.dir = argv[i];
        if (plat_is_dir(argv[i])) plat_list_dir(argv[i], on_file, &s);
        else add_zip(&s, argv[i]);
    }
    prep_result_t r = prepare_all(&s.ix, argv[1], on_progress, NULL);
    if (r == PREP_NO_ROMS) {
        fprintf(stderr, "No hay ninguna versión completa del juego. Chips que faltan:\n");
        for (int i = 0; i < rom_nversions; i++) {
            char missing[1024];
            if (rom_versions[i].hw != HW_GNG) continue;
            int n = rom_load(&s.ix, &rom_versions[i], NULL, missing, sizeof missing);
            fprintf(stderr, "  %-12s %d: %.60s%s\n", rom_versions[i].id, n, missing, strlen(missing) > 60 ? "..." : "");
        }
    } else if (r != PREP_OK) {
        fprintf(stderr, "No se puede escribir en %s (o falta memoria)\n", argv[1]);
    }
    rom_index_free(&s.ix);
    return r == PREP_OK ? 0 : 1;
}
