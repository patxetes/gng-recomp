#ifndef GNG_PNG_H
#define GNG_PNG_H

#include <stdint.h>

/* Lee un PNG y devuelve sus píxeles (0x00RRGGBB, alfa mezclado sobre negro,
   reservados con malloc) o NULL si no se puede. */
uint32_t *png_load(const char *path, int *w, int *h);

#endif
