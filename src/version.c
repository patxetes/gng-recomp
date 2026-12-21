/*
 * version.c - Elegir y cargar una versión del juego.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "version.h"
#include "debug.h"
#include "platform.h"
#include "runtime.h"
#include "video.h"
#ifdef GNG_ENGINE
#include "engine/engine.h"
#endif

static uint8_t maincpu[0x18000];
static uint8_t audiocpu[0x8000];
static int current = -1;

static int load_file(const char *path, void *buf, size_t size) {
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    size_t n = fread(buf, 1, size, f);
    fclose(f);
    return n == size ? 0 : -1;
}

/* Dónde están los datos de las versiones (lo que 'make' saca de las ROMs):
   instalado con ./instalar.sh, en ~/.local/share/gng-recomp/data o junto al
   ejecutable (../share/gng-recomp/data); sin instalar, en build/data. */
static int has_data(const char *dir) {
#ifdef GNG_ENGINE
    return engine_has_data(dir);
#else
    char p[600];
    snprintf(p, sizeof p, "%s/%s/maincpu.bin", dir, gng_versions[0].id);
    return plat_file_exists(p);
#endif
}

static char data_dir[512];

void version_set_data_dir(const char *dir) { snprintf(data_dir, sizeof data_dir, "%s", dir); }

/* The player's own folders, best first. Returns NULL when there are no more */
static const char *own_dir(int i) {
    static char d[512];
    const char *env;
    switch (i) {
    case 0:
        env = getenv("GNG_DATA");
        snprintf(d, sizeof d, "%s", env ? env : "");
        return d;
    case 1:
        env = getenv("RECOMPLAUNCHER_DATA");
        if (env && *env) snprintf(d, sizeof d, "%s/data", env); else d[0] = 0;
        return d;
    case 2:
        if (plat_portable()) snprintf(d, sizeof d, "%s/data", plat_exe_dir()); else d[0] = 0;
        return d;
    case 3:
        snprintf(d, sizeof d, "%s/data", plat_user_data_dir());
        return d;
    }
    return NULL;
}

/* 1 if some version was found in 'data_dir' */
static int find_data(void) {
    if (data_dir[0]) return 1;
    const char *d, *exe = plat_exe_dir();
    for (int i = 0; (d = own_dir(i)); i++)
        if (*d && has_data(d)) { version_set_data_dir(d); return 1; }
    /* installed for everyone; next to the program (build/gng, Windows); build/win and build/engine */
    static const char *const rel[] = { "../share/gng-recomp/data", "data", "../data" };
    for (int i = 0; *exe && i < 3; i++) {
        char p[600];
        snprintf(p, sizeof p, "%s/%s", exe, rel[i]);
        if (has_data(p)) { version_set_data_dir(p); return 1; }
    }
    return 0;
}

const char *version_data_dir(void) {
#ifdef GNG_ENGINE
    return version_target_dir();
#else
    if (!find_data()) version_set_data_dir("build/data");
    return data_dir;
#endif
}

const char *version_target_dir(void) {
    static char target[512];
    const char *d;
    if (data_dir[0]) return data_dir;
    /* a folder asked for on purpose is always the one, even if there is data elsewhere */
    for (int i = 0; i < 3; i++)
        if (*(d = own_dir(i))) { snprintf(target, sizeof target, "%s", d); return target; }
    if (find_data()) return data_dir;
    snprintf(target, sizeof target, "%s", own_dir(3));
    return target;
}

void versions_init(void) {
#ifdef GNG_ENGINE
    engine_scan(version_data_dir());
#endif
}

int version_select(const char *id) {
    if (!gng_nversions) {
        fprintf(stderr, "No version of the game prepared in %s\n", version_data_dir());
        return -1;
    }
    int i = 0;
    for (int k = 0; id && k < gng_nversions; k++)
        if (!strcmp(gng_versions[k].id, id)) i = k;
    char path[600];
    const char *vid = gng_versions[i].id, *dd = version_data_dir();
    snprintf(path, sizeof path, "%s/%s/maincpu.bin", dd, vid);
    if (load_file(path, maincpu, sizeof maincpu)) goto missing;
    snprintf(path, sizeof path, "%s/%s/audiocpu.bin", dd, vid);
    if (load_file(path, audiocpu, sizeof audiocpu)) goto missing;
    snprintf(path, sizeof path, "%s/%s/gfx.bin", dd, vid);
    if (video_init(path)) goto missing;
#ifdef GNG_ENGINE
    void (*run)(int32_t) = engine_load(i);
    if (!run) {
        fprintf(stderr, "The code of %s could not be compiled\n", vid);
        return -1;
    }
    cpu_run = run;
    engine_release_previous();
#else
    cpu_run = gng_versions[i].cpu_run;
#endif
    video_text_own_font(gng_versions[i].hw != HW_GNG);
    current = i;
    if (board_hw != gng_versions[i].hw) dbg.start_level = 0;   /* niveles de otro juego */
    board_hw = gng_versions[i].hw;
    board_init(maincpu, audiocpu);
    return i;
missing:
    fprintf(stderr, "%s is missing: build with 'make' (and, if you like, install with ./instalar.sh).\n", path);
    return -1;
}

int version_index(void) { return current; }
const gng_version_t *version_cur(void) { return &gng_versions[current < 0 ? 0 : current]; }
int version_is_gng(void) { return version_cur()->hw == HW_GNG; }
void version_reset(void) { board_init(maincpu, audiocpu); }
