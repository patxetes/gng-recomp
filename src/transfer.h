#ifndef GNG_TRANSFER_H
#define GNG_TRANSFER_H

/* Cambio de versión sin perder la partida.
 *
 * Se pide durante una partida de un jugador y queda pendiente hasta un
 * momento "limpio": cuando Arthur muere o cuando se pasa de nivel. Entonces
 * se guardan nivel, punto de control, vidas, puntuación, récord y arma, se
 * arranca la placa con la otra versión (a toda velocidad), se mete una
 * moneda, se pulsa start y, al acabar la intro, se restaura todo.
 * Si la partida termina antes (o es de dos jugadores), el cambio se hace al
 * acabar, como un reinicio normal. */

int  transfer_request(int version);  /* 1 si queda pendiente; 0 si no hay partida:
                                        entonces cámbiala ya con version_select() */
void transfer_cancel(void);
int  transfer_pending(void);         /* versión pendiente o -1 */
int  transfer_busy(void);
int  transfer_progress(void);       /* 0..100, para la pantalla de carga */            /* 1 mientras arranca la otra versión (ir rápido, sin sonido) */
void transfer_inputs(void);          /* antes de board_frame: los mandos los maneja él */
int  transfer_after_frame(void);     /* después de board_frame; 1 si acaba de cambiar de versión */

#endif
