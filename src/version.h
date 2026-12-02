#ifndef GNG_VERSION_H
#define GNG_VERSION_H

#include <stdint.h>

/* Versiones del juego compiladas en este ejecutable (tabla generada en
   build/versions.c por tools/build_versions.py según las ROMs de roms/) */
typedef struct {
    const char *id;         /* nombre del set de MAME: "gngb", "makaimurg"... */
    const char *name;       /* corto, para el menú */
    const char *desc;       /* línea de ayuda del menú */
    void (*cpu_run)(int32_t budget);    /* código recompilado de su programa */
    int cross;              /* 1: el arma 3 es el crucifijo */
    int invincible;         /* 1: tiene el interruptor de invencibilidad (DSW2 bit 7) */
} gng_version_t;

extern const gng_version_t gng_versions[];
extern const int gng_nversions;

/* Carpeta con los datos de las versiones (ver version.c) */
const char *version_data_dir(void);

/* Carga <datos>/<id>/ (ROMs y gráficos) y deja la placa recién encendida.
   Si id no existe usa la primera versión (gngb). Devuelve su índice o -1. */
int version_select(const char *id);
int version_index(void);
const gng_version_t *version_cur(void);
void version_reset(void);           /* apagar y encender la placa */

#endif
