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

/* The chips of the player's sets are kept here, so that a partial set added later works
   even if its parent was given another time or deleted. About 1.5 MB for all versions */
static const char *chips_dir(const char *data) {
    static char d[700];
    snprintf(d, sizeof d, "%s/chips", data);
    return d;
}

/* The version closest to being complete, to tell the player what is missing. 'ix' is
   what the player has just given */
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

/* The same, but if there were files that could not be read, that is the likely cause */
static void explain(const rom_index_t *ix, const arc_bad_t *bad, char *buf, size_t n) {
    if (bad->unsupported) snprintf(buf, n, "%s", tr(TXT_C_PREP_LOCKED));
    else if (bad->damaged) snprintf(buf, n, "%s", tr(TXT_C_PREP_BAD_FILE));
    else explain_missing(ix, buf, n);
}

/* ---- gng --prepare ---- */

/* <data>/prepared.txt is there only while the preparation is complete, so that a
   launcher knows whether it finished: removed at the start, written at the end.
   Its second line is the version found in the player's copy (the 'game' input) */
static int mark_prepared(const char *data, const char *copy) {
    char p[700], text[64];
    snprintf(p, sizeof p, "%s/prepared.txt", data);
    if (!copy) { remove(p); return 0; }
    int n = snprintf(text, sizeof text, PORT_VERSION "\n%s\n", copy);
    return write_if_changed(p, text, (size_t)n) < 0 ? -1 : 0;
}

/* Before removing it, the version noted by the last preparation, or "" */
static void last_copy(const char *data, char id[16]) {
    char p[700];
    snprintf(p, sizeof p, "%s/prepared.txt", data);
    id[0] = 0;
    FILE *f = fopen(p, "r");
    if (!f) return;
    if (fscanf(f, "%*s %15s", id) != 1) id[0] = 0;
    fclose(f);
}

/* The version the player's copy is: of the complete ones, the one that takes most
   chips from it. 'prefer' wins a tie, for files with several versions inside */
static const char *copy_version(const rom_index_t *all, const rom_index_t *copy, const char *prefer) {
    static const rom_index_t none;
    const rom_version_t *best = NULL;
    int most = 0;
    for (int i = 0; i < rom_nversions; i++) {
        const rom_version_t *v = &rom_versions[i];
        if (rom_load(all, v, NULL, NULL, 0)) continue;
        int have = rom_load(&none, v, NULL, NULL, 0) - rom_load(copy, v, NULL, NULL, 0);
        if (have > most || (have && have == most && !strcmp(v->id, prefer))) { best = v; most = have; }
    }
    return best ? best->id : "";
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

    char copy[16];
    last_copy(data, copy);
    if (!nin) mark_prepared(data, NULL);
    if (nin) {
        rom_index_t ix = {0}, game = {0};       /* everything, and only the copy */
        rom_index_t all = {0};                  /* and with the chips kept from before */
        arc_bad_t bad = {0};        /* of the first path with something that cannot be read */
        int worst = 0;
        char why[900];
        for (int i = 0; i < nin; i++) {
            arc_bad_t b = {0};
            const int ok = rom_index_add_path(&ix, in[i].path, &b) > 0;
            arc_bad_t again = {0};
            if (ok) rom_index_add_path(&all, in[i].path, &again);
            if (ok && !strcmp(in[i].id, "game")) rom_index_add_path(&game, in[i].path, &again);
            if (b.name[0] && !bad.name[0]) { bad = b; worst = i; }
            if (ok) continue;
            wrong_input(in[i].id, in[i].path, tr(b.unsupported ? TXT_C_PREP_LOCKED : TXT_C_PREP_BAD_FILE));
            rom_index_free(&ix);
            rom_index_free(&game);
            rom_index_free(&all);
            return 1;
        }
        /* files that are no good do not spoil what was prepared before */
        rom_index_load(&all, chips_dir(data));
        const int any = *copy_version(&all, &ix, "") != 0;
        if (any) mark_prepared(data, NULL);
        prep_result_t r = any ? prepare_all(&all, data, NULL, 0, on_step, NULL) : PREP_NO_ROMS;
        if (r == PREP_OK) rom_index_save(&ix, chips_dir(data));
        if (r == PREP_NO_ROMS) {
            explain(&ix, &bad, why, sizeof why);
            wrong_input(in[worst].id, in[worst].path, why);
        } else if (r != PREP_OK) {
            fprintf(stderr, tr(TXT_C_PREP_WRITE), data);
            fputc('\n', stderr);
        }
        const char *now = r == PREP_OK ? copy_version(&all, &game, cfg.version) : "";
        rom_index_free(&ix);
        rom_index_free(&game);
        rom_index_free(&all);
        if (r != PREP_OK) return 1;
        /* In the launcher, a new copy is the one to play. With the same one as last time
           (it prepares again after each update), the version chosen in the menu stays */
        if (launcher && !version && *now && strcmp(now, copy)) snprintf(cfg.version, sizeof cfg.version, "%s", now);
        if (*now) snprintf(copy, sizeof copy, "%s", now);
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
    if (mark_prepared(data, copy)) {
        fprintf(stderr, tr(TXT_C_PREP_WRITE), data);
        fputc('\n', stderr);
        return 1;
    }
    if (launcher) {
        /* The launcher shows the settings from this file, so it has to be there before the first game */
        snprintf(cfg.version, sizeof cfg.version, "%s", gng_versions[pick].id);
        if (!cfg.language[0]) snprintf(cfg.language, sizeof cfg.language, "%s", lang_default());
        config_save();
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
    /* under the launcher, only its data folder: updates replace the program's one */
    if (which == 0 && plat_launcher_data()) return NULL;
    snprintf(d[which], sizeof d[which], "%s/roms", which == 0 ? exe : plat_user_data_dir());
    return d[which];
}

static char problem[900], notice[200];

const char *setup_problem(void) { return problem; }
const char *setup_notice(void) { return notice; }

int setup_roms_folder(void) {
    rom_index_t ix = {0};
    arc_bad_t bad = {0};
    int added = 0;
    problem[0] = notice[0] = 0;
    for (int k = 0; k < 2; k++) {
        const char *d = roms_dir(k);
        if (d && plat_is_dir(d)) rom_index_add_path(&ix, d, &bad);
    }
    if (ix.n) {
        const char *data = version_target_dir();
        rom_index_t all = {0};
        for (int k = 0; k < 2; k++) {
            const char *d = roms_dir(k);
            arc_bad_t again = {0};
            if (d && plat_is_dir(d)) rom_index_add_path(&all, d, &again);
        }
        rom_index_load(&all, chips_dir(data));
        for (int i = 0; i < rom_nversions; i++) {
            const rom_version_t *v = &rom_versions[i];
            if (prep_version_ready(data, v)) continue;
            const int missing = rom_load(&all, v, NULL, NULL, 0);
            if (!missing) added++;
            /* nothing is said about the hidden game */
            else if (v->hw == HW_GNG && !notice[0] && rom_has_own_chips(&ix, v))
                snprintf(notice, sizeof notice, tr(TXT_MSG_ROM_PARTIAL), v->id, missing);
        }
        if (added && prepare_all(&all, data, NULL, 1, on_step, NULL) != PREP_OK) {
            fprintf(stderr, tr(TXT_C_PREP_WRITE), data);
            fputc('\n', stderr);
            added = 0;
        }
        /* also when nothing is new: these may be the parents of a set added later */
        if (added || gng_nversions) rom_index_save(&ix, chips_dir(data));
        rom_index_free(&all);
    }
    if (bad.name[0]) snprintf(notice, sizeof notice, tr(TXT_MSG_ROM_BAD), bad.name);
    /* There is something in the folder, but no game: say why */
    if (!added && !gng_nversions && (ix.n || bad.name[0])) {
        size_t n = 0;
        if (bad.name[0]) n = (size_t)snprintf(problem, sizeof problem, "%s: ", bad.name);
        explain(&ix, &bad, problem + n, sizeof problem - n);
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
