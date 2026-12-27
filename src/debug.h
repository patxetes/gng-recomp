#ifndef GNG_DEBUG_H
#define GNG_DEBUG_H

#include <stdint.h>

typedef struct {
    int panel;          /* panel F1 visible */
    int inf_lives;      /* vidas infinitas */
    int freeze_time;    /* tiempo congelado */
    int god;            /* modo dios: los enemigos y sus disparos no hacen daño */
    int start_level;    /* nivel con el que empieza la próxima partida (0 = el primero) */
    int weapon_req;     /* arma pedida (-1 = ninguna): se aplica en el siguiente frame */
    int force_weapon;   /* (pruebas) arma fijada durante toda la partida, -1 = no */
    int free_cam;       /* (curiosidad) cámara libre: Arthur puede volver hacia atrás sin tope */
    int diamond_req;    /* Diamond Run: diamantes que coger (+) o devolver (-) en el siguiente frame */
} debug_t;

extern debug_t dbg;

#include "gamevars.h"

#define DR_NUM_SCENES 46                 /* Diamond Run: escenas 1-46 */
void debug_after_frame(void);           /* aplica trucos y selector de nivel */
void debug_draw(uint32_t *fb);          /* panel y mensajes sobre la imagen */
void debug_message(const char *msg);    /* mensaje en pantalla durante ~2 s */
void debug_message_long(const char *m);  /* about 8 seconds */
void debug_draw_tag(uint32_t *fb, const char *s, uint32_t rgb, const char *s2);   /* REC / PLAY (+ 2.ª línea) */
void debug_push_command(uint16_t cmd);
extern int wide_edges;                   /* 16:9: Arthur llega casi al borde de la imagen ancha (3; en grabaciones de antes, 0, 1 o 2) */
extern int wide_objects;                 /* 16:9: objetos visibles en los márgenes */  /* encolar una orden del juego (0800 icono del arma, 0c00 marcador) */
const char *debug_weapon_name(int w);
int debug_save_state(const char *path);
int debug_load_state(const char *path);
#include <stddef.h>
size_t debug_state_size(int extra);
void debug_state_write(uint8_t *buf, int extra);
/* lo que recuerdan los ganchos de un frame a otro */
size_t debug_hooks_size(void);
void debug_hooks_save(uint8_t *p);
void debug_hooks_load(const uint8_t *p, int old);
void debug_hooks_reset(void);
int debug_state_read(const uint8_t *buf, size_t n, int extra);  /* 0 si vale */

#endif
