#ifndef GNG_CONFIG_H
#define GNG_CONFIG_H

#include <stdint.h>

/* Configuración del frontend SDL. Se guarda en
   $XDG_CONFIG_HOME/gng-recomp/gng.cfg (normalmente ~/.config/gng-recomp/gng.cfg).
   El modo sin ventana (gng_headless) no la lee: sus pruebas usan siempre
   los DIP switches por defecto de MAME. */
typedef struct {
    uint8_t dsw1, dsw2;     /* DIP switches tal cual los lee la placa (activos a 0) */
    uint8_t dr_dsw1, dr_dsw2;   /* los de Diamond Run (otro juego, otros interruptores) */
    int volume;             /* 0..100 % */
    int mute;
    int aspect43;           /* 1 = 4:3 de monitor arcade, 0 = píxeles cuadrados */
    int wide;               /* 1 = 16:9 (más escenario a los lados), 0 = 4:3 */
    int wide_original;      /* 1 = en 16:9, los objetos aparecen como en la placa */
    int wide_fix;           /* 16:9 corregido: suelo de los márgenes al día (solo si no es como la placa) */
    int scanlines;          /* 0 = no, 1 = suaves, 2 = marcadas */
    int crt;                /* máscara y resplandor de monitor: 0 no, 1 suave, 2 fuerte */
    int crt_curve;          /* pantalla abombada: 0 no, 1 baja, 2 media, 3 alta */
    int fullscreen;
    int fullscreen_once;    /* full screen only this time (Big Picture): not saved */
    int vsync;              /* experimental: sincronizar con el refresco de la pantalla */
    int state_slot;         /* ranura de los estados guardados (0-9) */
    int export_filters;     /* exportar vídeo con los filtros (los de la grabación) */
    int debug;              /* teclas de depuración y trucos (F1, L, T, G, W, +/-, F5/F7) */
    char version[16];       /* versión del juego: gngb, gngt, makaimurg, gngbl... */
    char language[8];       /* idioma del port: es, en... ("" = el del sistema) */
    int fast_cpu;           /* 1 = procesador al doble: sin ralentizaciones */
    int stereo;             /* 0 = mono (como la placa), 1 = estéreo, 2 = estéreo amplio */
    int hq_sound;           /* 1 = remuestreo de calidad alta (filtro sinc) */
    /* controles: "tecla:Left Ctrl; tecla:Z; mando:x" ("" = por defecto); los
       interpreta input.c. 8 acciones: arriba abajo izquierda derecha disparar
       saltar empezar moneda */
    char controls[2][8][96];
    /* botones del mando para la depuración ("" = por defecto, "-" = ninguno):
       panel vidas tiempo dios arma diamante guardar cargar */
    char paddbg[8][24];
    int direct_start;       /* 1 = EMPEZAR (o A en la demo) mete la moneda si hace falta */
} config_t;

extern config_t cfg;

#define DSW1_DEFAULT 0xDF   /* 1 moneda 1 crédito, sonido en la demo */
#define DSW2_DEFAULT 0xFB   /* 3 vidas, de pie, 20K 70K y cada 70K, dificultad normal */
#define DR_DSW1_DEFAULT 0x81    /* Diamond Run: 3 vidas, 1 moneda 1 crédito */
#define DR_DSW2_DEFAULT 0x07    /* Diamond Run: pérdida de energía normal */

void config_defaults(config_t *c);
int config_load(void);          /* 0 si había fichero */
int config_save(void);
const char *config_path(void);
const char *config_dir(void);   /* carpeta de la configuración (para otros ficheros) */
extern const char *const control_keys[8];   /* nombres de las acciones en el fichero */
extern const char *const paddbg_keys[8];    /* nombres de las acciones de depuración */

#endif
