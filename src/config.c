/*
 * config.c - Configuración persistente del frontend (fichero de texto
 * "clave = valor", editable a mano).
 */
#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "config.h"
#include "platform.h"

config_t cfg;

void config_defaults(config_t *c) {
    c->dsw1 = DSW1_DEFAULT;
    c->dsw2 = DSW2_DEFAULT;
    c->dr_dsw1 = DR_DSW1_DEFAULT;
    c->dr_dsw2 = DR_DSW2_DEFAULT;
    c->volume = 100;
    c->mute = 0;
    c->aspect43 = 1;
    c->wide = 0;
    c->scanlines = 0;
    c->crt = 0;
    c->crt_curve = 0;
    c->fullscreen = 0;
    c->vsync = 0;
    c->state_slot = 0;
    c->export_filters = 1;
    c->debug = 0;
    c->fast_cpu = 0;
    c->stereo = 1;
    c->hq_sound = 1;
    snprintf(c->version, sizeof c->version, "gngb");
    memset(c->controls, 0, sizeof c->controls);
    memset(c->paddbg, 0, sizeof c->paddbg);
    c->direct_start = 0;
}

static char path[512];

const char *config_path(void) {
    if (!path[0]) snprintf(path, sizeof path, "%s%cgng.cfg", plat_config_dir(), PLAT_SEP);
    return path;
}

const char *const control_keys[8] = {
    "arriba", "abajo", "izquierda", "derecha", "disparar", "saltar", "empezar", "moneda" };

const char *const paddbg_keys[8] = {
    "panel", "vidas", "tiempo", "dios", "arma", "diamante", "guardar", "cargar" };

const char *config_dir(void) { return plat_config_dir(); }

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
        else if (!strcmp(key, "dr_dsw1")) cfg.dr_dsw1 = (uint8_t)v;
        else if (!strcmp(key, "dr_dsw2")) cfg.dr_dsw2 = (uint8_t)v;
        else if (!strcmp(key, "volumen")) cfg.volume = clamp((int)v, 0, 100);
        else if (!strcmp(key, "silencio")) cfg.mute = v != 0;
        else if (!strcmp(key, "aspecto_4_3")) cfg.aspect43 = v != 0;
        else if (!strcmp(key, "formato")) cfg.wide = v == 2;     /* clave antigua: 2 era el ampliado */
        else if (!strcmp(key, "formato_16_9")) cfg.wide = v != 0;
        else if (!strcmp(key, "ampliado_como_la_placa")) cfg.wide_original = v != 0;
        else if (!strcmp(key, "margenes_corregidos")) cfg.wide_fix = v != 0;
        else if (!strcmp(key, "scanlines")) {
            if (v == 3) { cfg.scanlines = 2; cfg.crt = 2; old_crt = 1; }   /* «PANTALLA: CRT» de la 2026.12.02-2 */
            else cfg.scanlines = clamp((int)v, 0, 2);
        }
        else if (!strcmp(key, "crt")) cfg.crt = clamp((int)v, 0, 2);
        else if (!strcmp(key, "curvatura")) cfg.crt_curve = clamp((int)v, 0, 3);
        else if (!strcmp(key, "curvatura_crt")) old_curve = v != 0;
        else if (!strcmp(key, "pantalla_completa")) cfg.fullscreen = v != 0;
        else if (!strcmp(key, "vsync")) cfg.vsync = v != 0;
        else if (!strcmp(key, "exportar_con_filtros")) cfg.export_filters = v != 0;
        else if (!strcmp(key, "ranura_estado")) cfg.state_slot = v >= 0 && v <= 9 ? v : 0;
        else if (!strcmp(key, "inicio_rapido")) cfg.direct_start = v != 0;
        else if (!strncmp(key, "mando_depuracion_", 17)) {
            for (int a = 0; a < 8; a++)
                if (!strcmp(key + 17, paddbg_keys[a]))
                    sscanf(eq + 1, " %23[a-z0-9_-]", cfg.paddbg[a]);
        }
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
    if (!plat_is_dir(plat_config_dir())) plat_mkdir(plat_config_dir());   /* crear la carpeta si hace falta */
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
    fprintf(f, "dr_dsw1 = 0x%02X\n", cfg.dr_dsw1);
    fprintf(f, "dr_dsw2 = 0x%02X\n", cfg.dr_dsw2);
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
    fprintf(f, "# 16:9 con enemigos en los márgenes: suelo y paredes al día (cambia algo la lógica)\n");
    fprintf(f, "margenes_corregidos = %d\n", cfg.wide_fix);
    fprintf(f, "scanlines = %d   # 0 no, 1 suaves, 2 marcadas\n", cfg.scanlines);
    fprintf(f, "crt = %d         # 0 no, 1 suave, 2 fuerte\n", cfg.crt);
    fprintf(f, "curvatura = %d   # 0 no, 1 baja, 2 media, 3 alta\n", cfg.crt_curve);
    fprintf(f, "pantalla_completa = %d\n", cfg.fullscreen);
    fprintf(f, "vsync = %d\n", cfg.vsync);
    fprintf(f, "# ranura de los estados guardados (F5/F7; F6 cambia): 0-9\n");
    fprintf(f, "ranura_estado = %d\n", cfg.state_slot);
    fprintf(f, "# exportar grabaciones a vídeo con los filtros con que se grabaron\n");
    fprintf(f, "exportar_con_filtros = %d\n", cfg.export_filters);
    fprintf(f, "# 1 = EMPEZAR (o A en la demo) mete la moneda si no hay créditos\n");
    fprintf(f, "inicio_rapido = %d\n", cfg.direct_start);
    fprintf(f, "# botones del mando para la depuración: botón SDL, lefttrigger, righttrigger o -\n");
    for (int a = 0; a < 8; a++)
        if (cfg.paddbg[a][0]) fprintf(f, "mando_depuracion_%s = %s\n", paddbg_keys[a], cfg.paddbg[a]);
    fprintf(f, "# 1 = teclas de depuración y trucos (F1, L, T, G, W, +/-, F5/F7)\n");
    fprintf(f, "depuracion = %d\n", cfg.debug);
    fclose(f);
    return 0;
}
