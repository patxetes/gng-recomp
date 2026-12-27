#ifndef GNG_REPLAY_H
#define GNG_REPLAY_H
#include <stddef.h>
#include <stdint.h>

/* Grabación de partidas: una foto de la placa al empezar y, después, lo que
   entra en cada frame (mandos, DIP switches y trucos). Como el port hace lo
   mismo que la placa, al volver a meter esas entradas sale la misma partida,
   píxel a píxel. Ficheros .inp de pocos KB. No depende de SDL. */

enum { REC_IDLE, REC_RECORDING, REC_PLAYING };
extern int rec_mode;

/* meta: líneas "clave=valor\n" para la ficha (fecha, filtros...); al parar
   se añade el resumen: frames, trucos, procesador_rapido, nivel_max, puntos */
int  rec_start(const char *path, const char *meta);    /* 0 si ha empezado */
int  rec_read_meta(const char *path, char *buf, int n); /* "" si no tiene ficha */
int  meta_get(const char *meta, const char *key, char *out, int n);   /* 0 si está */
void rec_stop(void);
/* Versión del juego de una grabación (para cargarla antes de reproducir) */
int  rec_peek_version(const char *path, char *id, int n);
int  play_start(const char *path);      /* 0 = vale; -1 no se abre; -2 no es de esta versión del port */
void play_stop(void);
/* Cada frame, con las entradas ya puestas y antes de board_frame():
   grabando, las apunta; reproduciendo, las sustituye por las grabadas.
   Devuelve 0 si la reproducción acaba de terminar. */
int  rec_frame(void);
unsigned rec_frames(void);              /* frames grabados o reproducidos */

/* Reproductor: total de frames de la grabación y salto a cualquiera de ellos
   (hacia atrás también). Mientras se ve, se guarda una foto de la placa cada
   PLAY_KEY frames; para ir atrás se recalcula ese tramo desde su foto. Los
   frames recalculados no suenan. Deja la placa al principio del frame
   'target' (lo que se ve es el final del anterior). */
#define PLAY_KEY 60
unsigned play_total(void);
void play_seek(unsigned target);

/* La placa y todo lo que el port recuerda de un frame a otro (16:9 y ganchos): con esto la
   partida sigue exactamente igual */
size_t rec_state_size(void);
void rec_state_save(uint8_t *p);
int rec_state_load(const uint8_t *p, size_t n);

#endif
