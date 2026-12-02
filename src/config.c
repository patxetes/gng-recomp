/*
 * config.c - Configuración persistente del frontend (fichero de texto
 * "clave = valor", editable a mano).
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "config.h"

config_t cfg;

void config_defaults(config_t *c) {
    c->dsw1 = DSW1_DEFAULT;
    c->dsw2 = DSW2_DEFAULT;
    c->volume = 100;
    c->mute = 0;
    c->aspect43 = 1;
    c->wide = 0;
    c->scanlines = 0;
    c->crt = 0;
    c->crt_curve = 0;
    c->fullscreen = 0;
    c->debug = 0;
    c->fast_cpu = 0;
    c->stereo = 1;
    c->hq_sound = 1;
    snprintf(c->version, sizeof c->version, "gngb");
    memset(c->controls, 0, sizeof c->controls);
}

static char path[512];

const char *config_path(void) {
    if (!path[0]) {
        const char *xdg = getenv("XDG_CONFIG_HOME");
        const char *home = getenv("HOME");
        if (xdg && *xdg) snprintf(path, sizeof path, "%s/gng-recomp/gng.cfg", xdg);
        else if (home) snprintf(path, sizeof path, "%s/.config/gng-recomp/gng.cfg", home);
        else snprintf(path, sizeof path, "out/gng.cfg");
    }
    return path;
}

const char *const control_keys[8] = {
    "arriba", "abajo", "izquierda", "derecha", "disparar", "saltar", "empezar", "moneda" };

const char *config_dir(void) {
    static char dir[512];
    snprintf(dir, sizeof dir, "%s", config_path());
    char *slash = strrchr(dir, '/');
    if (slash) *slash = 0;
    return dir;
}

static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

int config_load(void) {
    config_defaults(&cfg);
    FILE *f = fopen(config_path(), "r");
    if (!f) return -1;
    char line[256], key[64];
    int old_crt = 0, old_curve = 0;      /* claves de la 2026.12.02-2 */
    while (fgets(line, sizeof line, f)) {
        char *eq = strchr(line, '=');
        if (line[0] == '#' || !eq) continue;
        if (sscanf(line, " %63[a-z0-9_]", key) != 1) continue;
        long v = strtol(eq + 1, NULL, 0);
        if (!strcmp(key, "dsw1")) cfg.dsw1 = (uint8_t)v;
        else if (!strcmp(key, "dsw2")) cfg.dsw2 = (uint8_t)v;
        else if (!strcmp(key, "volumen")) cfg.volume = clamp((int)v, 0, 100);
        else if (!strcmp(key, "silencio")) cfg.mute = v != 0;
        else if (!strcmp(key, "aspecto_4_3")) cfg.aspect43 = v != 0;
        else if (!strcmp(key, "formato")) cfg.wide = v == 2;     /* clave antigua: 2 era el ampliado */
        else if (!strcmp(key, "formato_16_9")) cfg.wide = v != 0;
        else if (!strcmp(key, "ampliado_como_la_placa")) cfg.wide_original = v != 0;
        else if (!strcmp(key, "scanlines")) {
            if (v == 3) { cfg.scanlines = 2; cfg.crt = 2; old_crt = 1; }   /* «PANTALLA: CRT» de la 2026.12.02-2 */
            else cfg.scanlines = clamp((int)v, 0, 2);
        }
        else if (!strcmp(key, "crt")) cfg.crt = clamp((int)v, 0, 2);
        else if (!strcmp(key, "curvatura")) cfg.crt_curve = clamp((int)v, 0, 3);
        else if (!strcmp(key, "curvatura_crt")) old_curve = v != 0;
        else if (!strcmp(key, "pantalla_completa")) cfg.fullscreen = v != 0;
        else if (!strcmp(key, "depuracion")) cfg.debug = v != 0;
        else if (!strcmp(key, "procesador_rapido")) cfg.fast_cpu = v != 0;
        else if (!strcmp(key, "estereo")) cfg.stereo = clamp((int)v, 0, 2);
        else if (!strcmp(key, "sonido_calidad_alta")) cfg.hq_sound = v != 0;
        else if (!strcmp(key, "version")) sscanf(eq + 1, " %15[a-z0-9]", cfg.version);
        else if (!strcmp(key, "idioma")) sscanf(eq + 1, " %7[a-zA-Z_-]", cfg.language);
        else if (!strncmp(key, "control", 7) && (key[7] == '1' || key[7] == '2') && key[8] == '_') {
            for (int a = 0; a < 8; a++)
                if (!strcmp(key + 9, control_keys[a])) {
                    char *v2 = eq + 1;
                    while (*v2 == ' ') v2++;
                    snprintf(cfg.controls[key[7] - '1'][a], sizeof cfg.controls[0][0], "%s", v2);
                    char *nl = strchr(cfg.controls[key[7] - '1'][a], '\n');
                    if (nl) *nl = 0;
                }
        }
    }
    if (old_crt && old_curve && cfg.crt_curve == 0) cfg.crt_curve = 2;
    fclose(f);
    return 0;
}

int config_save(void) {
    /* Crear la carpeta si hace falta */
    char dir[512];
    snprintf(dir, sizeof dir, "%s", config_path());
    char *slash = strrchr(dir, '/');
    if (slash) {
        *slash = 0;
        char *parent = strrchr(dir, '/');
        if (parent) { *parent = 0; mkdir(dir, 0755); *parent = '/'; }
        mkdir(dir, 0755);
    }
    FILE *f = fopen(config_path(), "w");
    if (!f) return -1;
    fprintf(f, "# Ghosts'n Goblins recompilado: configuración (se cambia desde el menú, Tab)\n");
    fprintf(f, "# DIP switches en hexadecimal, tal cual los lee la placa (por defecto DF / FB)\n");
    fprintf(f, "# versión del juego (set de MAME): gngb, gngt, makaimurg, gngbl\n");
    fprintf(f, "version = %s\n", cfg.version);
    fprintf(f, "# idioma del menú y los avisos: es, en (ficheros en lang/)\n");
    fprintf(f, "idioma = %s\n", cfg.language);
    fprintf(f, "# nombre para la tabla de puntuaciones (hasta 10 letras)\n");
    fprintf(f, "# controles: tecla:<nombre SDL> y mando:<botón SDL>, separados por ';'\n");
    for (int p = 0; p < 2; p++)
        for (int a = 0; a < 8; a++)
            fprintf(f, "control%d_%s = %s\n", p + 1, control_keys[a], cfg.controls[p][a]);
    fprintf(f, "# 1 = procesador al doble de velocidad (sin las ralentizaciones de la placa)\n");
    fprintf(f, "procesador_rapido = %d\n", cfg.fast_cpu);
    fprintf(f, "dsw1 = 0x%02X\n", cfg.dsw1);
    fprintf(f, "dsw2 = 0x%02X\n", cfg.dsw2);
    fprintf(f, "volumen = %d\n", cfg.volume);
    fprintf(f, "silencio = %d\n", cfg.mute);
    fprintf(f, "# 0 = mono como la placa, 1 = estéreo, 2 = estéreo amplio\n");
    fprintf(f, "estereo = %d\n", cfg.stereo);
    fprintf(f, "# 1 = remuestreo de calidad alta (filtro sinc), 0 = interpolación lineal\n");
    fprintf(f, "sonido_calidad_alta = %d\n", cfg.hq_sound);
    fprintf(f, "aspecto_4_3 = %d\n", cfg.aspect43);
    fprintf(f, "# 1 = 16:9 con más escenario a los lados, 0 = 4:3\n");
    fprintf(f, "formato_16_9 = %d\n", cfg.wide);
    fprintf(f, "# 1 = en 16:9, enemigos y objetos aparecen en el borde de siempre\n");
    fprintf(f, "ampliado_como_la_placa = %d\n", cfg.wide_original);
    fprintf(f, "scanlines = %d   # 0 no, 1 suaves, 2 marcadas\n", cfg.scanlines);
    fprintf(f, "crt = %d         # 0 no, 1 suave, 2 fuerte\n", cfg.crt);
    fprintf(f, "curvatura = %d   # 0 no, 1 baja, 2 media, 3 alta\n", cfg.crt_curve);
    fprintf(f, "pantalla_completa = %d\n", cfg.fullscreen);
    fprintf(f, "# 1 = teclas de depuración y trucos (F1, L, T, G, W, +/-, F5/F7)\n");
    fprintf(f, "depuracion = %d\n", cfg.debug);
    fclose(f);
    return 0;
}
