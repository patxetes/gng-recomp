#ifndef GNG_SCORES_H
#define GNG_SCORES_H

#include <stdint.h>

/* Histórico de puntuaciones del port (la tabla del propio juego se borra al
   apagar, como en la recreativa, y el port no la toca). Cada partida que
   entra entre las 10 mejores de su versión se apunta con las iniciales que
   se pusieron en el juego, la fase, la fecha y marcas de cómo se jugó:
     T  trucos del modo depuración (vidas infinitas, tiempo, modo dios,
        nivel inicial, cambio de arma) o un estado cargado con F7
     R  procesador rápido (sin ralentizaciones)
     V  se cambió de versión en mitad de la partida
   Se guarda en ~/.config/gng-recomp/puntuaciones.txt. */

#define SCORE_TRICKS  1
#define SCORE_FAST    2
#define SCORE_VERSION 4

typedef struct {
    char version[16];
    uint32_t score;         /* puntos (decimal) */
    int level;              /* 1..7 */
    char date[11];          /* AAAA-MM-DD */
    int flags;
    char name[16];
} score_t;

void scores_init(const char *dir);     /* carga el fichero */
/* Cada frame tras board_frame. fast = procesador rápido; transfer = se está
   arrancando otra versión para seguir la partida */
void scores_frame(int fast, int transfer);
void scores_flag(int flags);           /* marcar la partida en curso */
void scores_abort(void);               /* reinicio o salida: la partida no cuenta */

/* Lista ordenada (mejor primero) de una versión, o de todas si version es
   NULL. Devuelve cuántas hay (como mucho max). */
int scores_list(const char *version, const score_t **out, int max);
/* La última apuntada (para el aviso al acabar), o NULL */
const score_t *scores_last(int *position);

#endif
