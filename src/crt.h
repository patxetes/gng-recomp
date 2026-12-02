#ifndef GNG_CRT_H
#define GNG_CRT_H

#include <stdint.h>

/* Efecto de monitor: src es la imagen de la placa (sw x sh); dst, de w x h,
   ya con la proporción de pantalla (lo mejor: h múltiplo de sh).
   scan: scanlines 0 no, 1 suaves, 2 marcadas; crt: máscara y resplandor
   0 no, 1 suave, 2 fuerte; curvature: 0 no, 1 baja, 2 media, 3 alta. */
void crt_render(const uint32_t *src, int sw, int sh, uint32_t *dst, int w, int h,
                int scan, int crt, int curvature);

#endif
