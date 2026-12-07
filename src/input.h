#ifndef GNG_INPUT_H
#define GNG_INPUT_H

#include <SDL.h>

/* Controles de los dos jugadores: teclas y botones configurables.
   Cada acción admite hasta 2 teclas y 2 botones del mando del jugador.
   El stick izquierdo de cada mando mueve siempre.

   En el mueble vertical los dos jugadores se turnan con los mismos controles
   (la placa lee el puerto del jugador 1 en los dos turnos), así que los
   controles del jugador 2 también van a ese puerto. Con el DIP «MUEBLE: MESA»
   cada jugador tiene su puerto. */
enum { ACT_UP, ACT_DOWN, ACT_LEFT, ACT_RIGHT, ACT_FIRE, ACT_JUMP, ACT_START, ACT_COIN,
       NUM_ACTIONS };

typedef struct {
    int keys[2];        /* SDL_Scancode; 0 = nada */
    int buttons[2];     /* SDL_GameControllerButton; -1 = nada */
} binding_t;

extern binding_t binds[2][NUM_ACTIONS];

void input_defaults(int player);
/* VALORES POR DEFECTO de un jugador (quita esas teclas al otro si las usaba) */
void input_reset_player(int player);
void input_load(void);                 /* de cfg.controls */
void input_save(void);                 /* a cfg.controls */

void input_open_pads(void);
void input_close_pads(void);
int  input_device_event(const SDL_Event *e);   /* mandos conectados/quitados; 1 si era eso */
const char *input_pad_name(int player);

/* Moneda y empezar: la placa necesita un pulso limpio. Se encolan al pulsar */
int  input_press_event(const SDL_Event *e);    /* 1 si era moneda o empezar */
/* Mando: moneda y empezar al soltar; 2 = Select+Start (abrir el menú), 1 = usado */
int  input_pad_event(const SDL_Event *e);
void input_pad_forget(void);            /* al abrir o cerrar el menú */
int  input_button_bound(int button);    /* ¿es de alguna acción de algún jugador? */
void input_block_held(void);           /* al volver al juego: ignorar lo pulsado */
void input_read(void);                 /* pone los puertos de la placa (cada frame) */

int  input_key_bound(SDL_Scancode sc); /* la tecla está asignada a alguna acción */
int  input_reserved(SDL_Scancode sc);  /* teclas fijas del port: no se pueden asignar */

/* Para el menú */
const char *input_binding_text(int player, int act, char *buf, size_t n);
/* Captura de una tecla o botón para (player, act). Devuelve 1 si ha
   terminado (asignado, borrado o cancelado), 0 si hay que seguir esperando */
int  input_capture(int player, int act, const SDL_Event *e);

#endif
