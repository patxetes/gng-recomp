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

const char *version_data_dir(void) {
    static char dir[512];
    if (dir[0]) return dir;
    const char *env = getenv("GNG_DATA");
    const char *exe = plat_exe_dir();
    if (env && *env && (snprintf(dir, sizeof dir, "%s", env), has_data(dir))) return dir;
    if ((snprintf(dir, sizeof dir, "%s/data", plat_user_data_dir()), has_data(dir))) return dir;
    if (*exe) {
        snprintf(dir, sizeof dir, "%s/../share/gng-recomp/data", exe);
        if (has_data(dir)) return dir;
        snprintf(dir, sizeof dir, "%s/data", exe);          /* build/gng -> build/data; Windows instalado */
        if (has_data(dir)) return dir;
        snprintf(dir, sizeof dir, "%s/../data", exe);       /* build/win/gng.exe -> build/data */
        if (has_data(dir)) return dir;
    }
    snprintf(dir, sizeof dir, "build/data");
    return dir;
}

void versions_init(void) {
#ifdef GNG_ENGINE
    engine_scan(version_data_dir());
#endif
}

int version_select(const char *id) {
    if (!gng_nversions) {
        fprintf(stderr, "No hay ninguna versión del juego preparada en %s\n", version_data_dir());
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
        fprintf(stderr, "No se ha podido compilar el código de %s\n", vid);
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
    fprintf(stderr, "Falta %s: compila con 'make' (y, si quieres, instala con ./instalar.sh).\n", path);
    return -1;
}

int version_index(void) { return current; }
const gng_version_t *version_cur(void) { return &gng_versions[current < 0 ? 0 : current]; }
int version_is_gng(void) { return version_cur()->hw == HW_GNG; }
void version_reset(void) { board_init(maincpu, audiocpu); }
