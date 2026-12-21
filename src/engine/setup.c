/*
 * setup.c - First-run setup of the engine: 'gng --prepare' and the 'roms' folder.
 *
 * Preparing writes the data of every complete version found, which is quick and
 * small, but compiles only the one that is going to be played: the others are
 * compiled the first time they are chosen (engine.c).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "engine.h"
#include "setup.h"
#include "../config.h"
#include "../lang.h"
#include "../platform.h"
#include "../port_version.h"
#include "../version.h"
#include "../prepare/prepare.h"
#include "../prepare/strbuf.h"

#define MAX_INPUTS 32       /* as many as Recomp Launcher allows */

static int launcher;        /* 1: write in the launcher's format */

/* ---- output ---- */

static void progress(double part, const char *text) {
    if (launcher) printf("progress %.2f %s\n", part, text);
    else printf("  %s\n", text);
    fflush(stdout);
}

/* A file that is no good. The launcher marks it and lets the player pick another */
static void wrong_input(const char *id, const char *path, const char *reason) {
    if (launcher) printf("wrong-input %s %s\n", id, reason);
    fprintf(stderr, "%s: %s\n", path, reason);
}

static void on_step(int done, int total, const rom_version_t *v, void *ctx) {
    (void)ctx;
    char t[160];
    /* the hidden game is prepared like the rest, but nothing is said about it */
    if (v->hw != HW_GNG) return;
    snprintf(t, sizeof t, tr(TXT_C_PREP_DATA), v->id);
    progress(0.5 * done / total, t);
}

/* ---- why a set of files is not enough ---- */

/* The version closest to being complete, to tell the player what is missing */
static void explain_missing(const rom_index_t *ix, char *buf, size_t n) {
    const rom_version_t *best = NULL;
    int least = 0, most = 0;            /* chips missing and chips there, of the best one */
    static const rom_index_t none;
    for (int i = 0; i < rom_nversions; i++) {
        const rom_version_t *v = &rom_versions[i];
        if (v->hw != HW_GNG) continue;
        int m = rom_load(ix, v, NULL, NULL, 0), have = rom_load(&none, v, NULL, NULL, 0) - m;
        if (have > most || (have && have == most && m < least)) { best = v; least = m; most = have; }
    }
    if (!best) {     /* not a single chip of the game */
        snprintf(buf, n, "%s", tr(TXT_C_PREP_NO_CHIPS));
        return;
    }
    snprintf(buf, n, tr(TXT_C_PREP_INCOMPLETE), best->id, least);
}

/* ---- gng --prepare ---- */

/* <data>/prepared.txt is there only while the preparation is complete, so that a
   launcher knows whether it finished: removed at the start, written at the end */
static int mark_prepared(const char *data, int on) {
    char p[700];
    snprintf(p, sizeof p, "%s/prepared.txt", data);
    if (!on) { remove(p); return 0; }
    return write_if_changed(p, PORT_VERSION "\n", strlen(PORT_VERSION "\n")) < 0 ? -1 : 0;
}

static const char *option(const char *arg, const char *name) {
    size_t n = strlen(name);
    return !strncmp(arg, name, n) && arg[n] == '=' ? arg + n + 1 : NULL;
}

int setup_cli(int argc, char **argv) {
    const char *data = NULL, *version = NULL, *v;
    struct { char id[32]; const char *path; } in[MAX_INPUTS];
    int nin = 0;
    launcher = getenv("RECOMPLAUNCHER") != NULL;
    config_load();
    if (!cfg.language[0] || lang_select(cfg.language) < 0) lang_select(lang_default());

    for (int i = 2; i < argc; i++) {
        const char *a = argv[i], *path = a;
        if ((v = option(a, "--data"))) { data = v; continue; }
        if ((v = option(a, "--version"))) { version = v; continue; }
        snprintf(in[nin].id, sizeof in[nin].id, "game");
        if ((v = option(a, "--input"))) {
            const char *colon = strchr(v, ':');
            if (!colon || colon == v || (size_t)(colon - v) >= sizeof in[nin].id) goto usage;
            snprintf(in[nin].id, sizeof in[nin].id, "%.*s", (int)(colon - v), v);
            path = colon + 1;
        } else if (a[0] == '-') {
            goto usage;
        }
        if (nin == MAX_INPUTS - 1) goto usage;
        in[nin++].path = path;
    }
    if (version) {
        int known = 0;
        for (int i = 0; i < rom_nversions; i++) known |= !strcmp(rom_versions[i].id, version);
        if (!known) { fprintf(stderr, tr(TXT_C_PREP_UNKNOWN), version); fputc('\n', stderr); return 2; }
    }
    if (data) version_set_data_dir(data);
    data = nin ? version_target_dir() : version_data_dir();

    mark_prepared(data, 0);
    if (nin) {
        rom_index_t ix = {0};
        char why[900];
        for (int i = 0; i < nin; i++) {
            if (rom_index_add_path(&ix, in[i].path, NULL) > 0) continue;
            wrong_input(in[i].id, in[i].path, tr(TXT_C_PREP_BAD_ZIP));
            rom_index_free(&ix);
            return 1;
        }
        prep_result_t r = prepare_all(&ix, data, NULL, 0, on_step, NULL);
        if (r == PREP_NO_ROMS) {
            explain_missing(&ix, why, sizeof why);
            wrong_input(in[0].id, in[0].path, why);
        } else if (r != PREP_OK) {
            fprintf(stderr, tr(TXT_C_PREP_WRITE), data);
            fputc('\n', stderr);
        }
        rom_index_free(&ix);
        if (r != PREP_OK) return 1;
    }

    engine_scan(data);
    if (!gng_nversions) {
        fprintf(stderr, tr(TXT_C_PREP_NOTHING), data);
        fputc('\n', stderr);
        return 1;
    }
    /* The version asked for, the one in the settings or the first one there is */
    int pick = 0;
    for (int i = 0; i < gng_nversions; i++)
        if (!strcmp(gng_versions[i].id, version ? version : cfg.version)) pick = i;
    if (version && strcmp(gng_versions[pick].id, version)) {
        fprintf(stderr, tr(TXT_MSG_REC_NO_VERSION), version);
        fputc('\n', stderr);
        return 1;
    }
    progress(0.5, tr(TXT_C_PREP_CODE));
    if (!engine_load(pick)) { fprintf(stderr, "%s\n", tr(TXT_C_PREP_COMPILE)); return 1; }
    if (mark_prepared(data, 1)) {
        fprintf(stderr, tr(TXT_C_PREP_WRITE), data);
        fputc('\n', stderr);
        return 1;
    }
    progress(1, tr(TXT_C_PREP_DONE));
    return 0;

usage:
    fprintf(stderr, "%s --prepare [--data=DIR] [--version=SET] [--input=ID:PATH] [PATH...]\n", argv[0]);
    return 2;
}

/* ---- the 'roms' folder ---- */

static const char *roms_dir(int which) {
    static char d[2][600];
    const char *exe = plat_exe_dir();
    if (which == 0 && !*exe) return NULL;
    snprintf(d[which], sizeof d[which], "%s/roms", which == 0 ? exe : plat_user_data_dir());
    return d[which];
}

int setup_roms_folder(void) {
    rom_index_t ix = {0};
    int added = 0, bad = 0;
    for (int k = 0; k < 2; k++) {
        const char *d = roms_dir(k);
        if (d && plat_is_dir(d)) rom_index_add_path(&ix, d, &bad);
    }
    if (ix.n) {
        const char *data = version_target_dir();
        for (int i = 0; i < rom_nversions; i++)
            added += !prep_version_ready(data, &rom_versions[i]) && !rom_load(&ix, &rom_versions[i], NULL, NULL, 0);
        if (added && prepare_all(&ix, data, NULL, 1, on_step, NULL) != PREP_OK) {
            fprintf(stderr, tr(TXT_C_PREP_WRITE), data);
            fputc('\n', stderr);
            added = 0;
        } else if (!added && !gng_nversions) {
            char why[900];
            explain_missing(&ix, why, sizeof why);
            fprintf(stderr, "%s\n", why);
        }
    }
    rom_index_free(&ix);
    return added;
}

const char *setup_roms_dir(void) {
    for (int k = 0; k < 2; k++) {
        const char *d = roms_dir(k);
        if (!d) continue;
        plat_mkdir(d);
        if (plat_is_dir(d)) return d;
    }
    return "roms";
}
