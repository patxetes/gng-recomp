/*
 * main_prepare.c - Command line front end of the preparation step.
 *
 *     build/gng_prepare OUTDIR ARCHIVE_OR_FOLDER...   (zip or 7z)
 *     build/gng_prepare --table      (version table, for tools/check_prepare.py)
 *
 * 'make' does not use it yet: it still runs the Python tools.
 */
#include <stdio.h>
#include <string.h>
#include "prepare.h"
#include "../platform.h"
#include "../version.h"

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
        fprintf(stderr, "Usage: %s OUTPUT_FOLDER ARCHIVE_OR_FOLDER...  (zip or 7z)\n", argv[0]);
        return 2;
    }
    rom_index_t ix = {0};
    char data[600];
    for (int i = 2; i < argc; i++) {
        arc_bad_t bad = {0};
        rom_index_add_path(&ix, argv[i], &bad);
        if (bad.damaged) fprintf(stderr, "  warning: damaged files, or not a zip or 7z, in %s: %d\n", argv[i], bad.damaged);
        if (bad.unsupported)
            fprintf(stderr, "  warning: files with a password or an unsupported compression method in %s: %d\n", argv[i], bad.unsupported);
    }
    snprintf(data, sizeof data, "%s/data", argv[1]);
    prep_result_t r = prepare_all(&ix, data, argv[1], 0, on_progress, NULL);
    if (r == PREP_NO_ROMS) {
        fprintf(stderr, "No complete version of the game. Missing chips:\n");
        for (int i = 0; i < rom_nversions; i++) {
            char missing[1024];
            if (rom_versions[i].hw != HW_GNG) continue;
            int n = rom_load(&ix, &rom_versions[i], NULL, missing, sizeof missing);
            fprintf(stderr, "  %-12s %d: %.60s%s\n", rom_versions[i].id, n, missing, strlen(missing) > 60 ? "..." : "");
        }
    } else if (r != PREP_OK) {
        fprintf(stderr, "Cannot write to %s (or out of memory)\n", argv[1]);
    }
    rom_index_free(&ix);
    return r == PREP_OK ? 0 : 1;
}
