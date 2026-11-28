#ifndef GNG_VIDEO_H
#define GNG_VIDEO_H

#include <stdint.h>

#define SCREEN_W 256
#define SCREEN_H 224          /* líneas visibles 16..239 */

/* Carga build/gfx.bin (gráficos ya decodificados por tools/recomp.py) */
int video_init(const char *gfx_path);

/* Dibuja la pantalla actual de 'board' en fb (SCREEN_W x SCREEN_H, 0x00RRGGBB) */
void video_render(uint32_t *fb);

#endif
