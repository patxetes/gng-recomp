/*
 * version.c - Elegir y cargar una versión del juego.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "version.h"
#include "runtime.h"
#include "video.h"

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
    char p[600];
    snprintf(p, sizeof p, "%s/%s/maincpu.bin", dir, gng_versions[0].id);
    return access(p, R_OK) == 0;
}

const char *version_data_dir(void) {
    static char dir[512];
    if (dir[0]) return dir;
    const char *env = getenv("GNG_DATA");
    const char *home = getenv("HOME");
    const char *xdg = getenv("XDG_DATA_HOME");
    char exe[400];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    if (env && *env && (snprintf(dir, sizeof dir, "%s", env), has_data(dir))) return dir;
    if (xdg && *xdg && (snprintf(dir, sizeof dir, "%s/gng-recomp/data", xdg), has_data(dir))) return dir;
    if (home && (snprintf(dir, sizeof dir, "%s/.local/share/gng-recomp/data", home), has_data(dir))) return dir;
    if (n > 0) {
        exe[n] = 0;
        char *slash = strrchr(exe, '/');
        if (slash) {
            *slash = 0;
            snprintf(dir, sizeof dir, "%s/../share/gng-recomp/data", exe);
            if (has_data(dir)) return dir;
            snprintf(dir, sizeof dir, "%s/data", exe);          /* build/gng -> build/data */
            if (has_data(dir)) return dir;
        }
    }
    snprintf(dir, sizeof dir, "build/data");
    return dir;
}

int version_select(const char *id) {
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
    current = i;
    cpu_run = gng_versions[i].cpu_run;
    board_init(maincpu, audiocpu);
    return i;
missing:
    fprintf(stderr, "Falta %s: compila con 'make' (y, si quieres, instala con ./instalar.sh).\n", path);
    return -1;
}

int version_index(void) { return current; }
const gng_version_t *version_cur(void) { return &gng_versions[current < 0 ? 0 : current]; }
void version_reset(void) { board_init(maincpu, audiocpu); }
