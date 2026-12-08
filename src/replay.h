#ifndef GNG_REPLAY_H
#define GNG_REPLAY_H

/* Grabación de partidas: una foto de la placa al empezar y, después, lo que
   entra en cada frame (mandos, DIP switches y trucos). Como el port hace lo
   mismo que la placa, al volver a meter esas entradas sale la misma partida,
   píxel a píxel. Ficheros .inp de pocos KB. No depende de SDL. */

enum { REC_IDLE, REC_RECORDING, REC_PLAYING };
extern int rec_mode;

int  rec_start(const char *path);       /* 0 si ha empezado */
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

#endif
