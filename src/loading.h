#ifndef GNG_LOADING_H
#define GNG_LOADING_H

#include <stdint.h>

/* Pantalla de carga en out (SCREEN_W x SCREEN_H): "CARGANDO...", la línea
   dada (la versión) y la barra (progress 0..100). Si existe
   <config>/pantalla_carga.png, de fondo. ticks: ms, para animar los puntos. */
void loading_draw(uint32_t *out, const char *line, int progress, unsigned ticks, int wide);
/* El frame ya no es la pantalla de carga */
void loading_off(void);
/* 16:9: pone el fondo de carga en los márgenes si este frame es de carga */
void loading_margins(uint32_t *fb_wide);

#endif
