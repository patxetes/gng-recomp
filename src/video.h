#ifndef GNG_VIDEO_H
#define GNG_VIDEO_H

#include <stdint.h>

#define SCREEN_W 256
#define SCREEN_H 224          /* líneas visibles 16..239 */

/* Modo 16:9: 43 píxeles más a cada lado (342 de ancho = 16:9 con los píxeles
   de un monitor arcade 4:3) */
#define WIDE_MARGIN 43
#define WIDE_W (SCREEN_W + 2 * WIDE_MARGIN)
extern int wide_fix;                    /* 16:9 corregido: fondo de los márgenes al día en la memoria del juego */
void video_wide_fill(void);
void video_map_refresh(void);

/* Carga build/gfx.bin (gráficos ya decodificados por tools/recomp.py) */
int video_init(const char *gfx_path);

/* Dibuja la pantalla actual de 'board' en fb (SCREEN_W x SCREEN_H, 0x00RRGGBB) */
void video_render(uint32_t *fb);

/* 16:9 ampliado. El juego solo dibuja el fondo que va a ver: cada columna
   nueva de 16 píxeles justo antes de que entre por la derecha. Llevamos la
   cuenta de qué columna del nivel hay en cada columna del mapa de vídeo, y
   en los márgenes solo se enseña lo que es seguro (el resto, en negro).
   video_wide_track() se llama al final de cada frame (board_frame). */
void video_wide_track(void);
/* Rellena los márgenes de out (WIDE_W x SCREEN_H): fondo y sprites si
   extend y hay partida; si no, negro. No toca las 256 columnas del centro. */
/* Mientras Arthur anda por los márgenes: pone en el fondo del juego las columnas
   de ahí (el juego solo guarda las que pasan por la pantalla 4:3) */
#define EDGE_EXTRA 33
#define EDGE_LEFT (-28)        /* y de aquí no pasa, tampoco subido en una plataforma */
extern int video_edge_ok;       /* cuántos píxeles más puede andar este frame (0: no se han podido poner) */
void video_edge_fill(void);
void video_map_fix(void);
void video_render_margins(uint32_t *out, int extend);
int video_wide_map_ok(void);
void video_wide_stats(int *n, int *bad);    /* tiles comprobados y fallidos (investigación) */            /* el mapa de la ROM coincide (margen derecho) */

/* Escribe texto con la fuente de la propia ROM (códigos ASCII) en la
   cuadrícula de 32x28 caracteres de 8x8 */
void video_text(uint32_t *fb, int col, int row, const char *s, uint32_t rgb);

/* UTF-8 para la fuente de la ROM: siguiente carácter como letra base en
   mayúsculas (avanza *s) y la marca que lleva encima o debajo */
enum { MARK_NONE, MARK_ACUTE, MARK_GRAVE, MARK_CIRC, MARK_DIAER, MARK_TILDE,
       MARK_CEDIL, MARK_INVERT, MARK_BREVE, MARK_ROTL, MARK_ROTR };   /* ROTL/ROTR: girada 90° */
int video_utf8_next(const char **s, int *mark);
int video_text_len(const char *s);
void video_text_own_font(int on);       /* 1: fuente del port en vez de la de la ROM */      /* en caracteres (no bytes) */

/* Estado del 16:9 entre frames (para el reproductor de grabaciones) */
size_t video_wide_state_size(void);
void video_wide_reset(void);
void video_wide_state_save(uint8_t *p);
void video_wide_state_load(const uint8_t *p, int old);     /* old: de una grabación GNGMEM01 */
size_t video_wide_state_cut(void);      /* lo que ocupa lo que aquella no tenía */

#endif
