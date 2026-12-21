#ifndef GNG_VERSION_H
#define GNG_VERSION_H

#include <stdint.h>

/* Versions of the game that can be played. In the normal build the table is
   build/versions.c, made by tools/build_versions.py from the ROMs in roms/; the
   engine without the game fills it at startup (src/engine/engine.c) */
typedef struct {
    const char *id;         /* nombre del set de MAME: "gngb", "makaimurg"... */
    const char *name;       /* corto, para el menú */
    const char *desc;       /* línea de ayuda del menú */
    void (*cpu_run)(int32_t budget);    /* recompiled code of its program (NULL in the engine: it is loaded on demand) */
    int cross;              /* 1: el arma 3 es el crucifijo */
    int invincible;         /* 1: tiene el interruptor de invencibilidad (DSW2 bit 7) */
    int hw;                 /* placa: HW_GNG, o HW_DIAMRUN (otro juego en la misma placa) */
    int hidden;             /* 1: no sale en la lista de versiones del menú */
} gng_version_t;

#define HW_GNG      0
#define HW_DIAMRUN  1

extern const gng_version_t *gng_versions;
extern int gng_nversions;

/* Call it before anything else that uses the table */
void versions_init(void);

/* Carpeta con los datos de las versiones (ver version.c) */
const char *version_data_dir(void);
/* Use this one instead of looking for it */
void version_set_data_dir(const char *dir);
/* Where to put the data of new versions (engine only): the folder asked for
   ($GNG_DATA, Recomp Launcher's, or next to the program in portable mode); if
   none, the one that already has data; if none, the user's data folder */
const char *version_target_dir(void);

/* Carga <datos>/<id>/ (ROMs y gráficos) y deja la placa recién encendida.
   Si id no existe usa la primera versión (gngb). Devuelve su índice o -1. */
int version_select(const char *id);
int version_index(void);
const gng_version_t *version_cur(void);
/* 1 si lo que corre es Ghosts'n Goblins: puntuaciones, depuración, DIP del
   menú y cambio de versión en plena partida leen su RAM y solo valen para él */
int version_is_gng(void);
void version_reset(void);           /* apagar y encender la placa */

#endif
