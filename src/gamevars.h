#ifndef GNG_GAMEVARS_H
#define GNG_GAMEVARS_H

/* Variables del juego en la RAM del 6809. Están en las mismas direcciones en
   las 14 versiones (tabla completa en docs/HARDWARE.md). */
#define RAM_MODE        0x02   /* 0 arranque, 1 demo, 2 partida */
#define RAM_CMD_WPTR    0x10   /* puntero de escritura de la cola de órdenes (0100-013f) */
#define RAM_CREDITS     0x22   /* 2 bytes */
#define RAM_TWO_PLAYERS 0x26   /* 0 = un jugador */
#define RAM_PLAYING     0x28   /* 1 durante la partida */
#define RAM_LIVES       0x60   /* vidas de reserva: 0 = se juega la última */
#define RAM_BONUS_GIVEN 0x63   /* vidas extra ya dadas por puntos */
#define RAM_NEXT_BONUS  0x65   /* puntos de la siguiente vida extra (BCD, x10000) */
#define RAM_SCORE       0x68   /* 4 bytes BCD */
#define RAM_INTRO_DONE  0x71   /* 0 durante la intro de la princesa, 1 después */
#define RAM_LEVEL       0x72   /* 0..6 */
#define RAM_WEAPON      0x73   /* 0..4 */
#define RAM_CHECKPT     0x81   /* 1 = punto de control de la mitad alcanzado */
#define RAM_TIME        0xAA   /* 2 bytes, segundos */
#define RAM_TOP         0xD0   /* 4 bytes BCD: récord */

#define RAM_SUB         0x05   /* in a game: 1 playing, 2 game over, 3 initials, 4 continue */
#define RAM_PHASE       0x08   /* while playing: 0 map, 1 level, 2 end of the level, 3 life lost */
#define RAM_STEP        0x0B   /* step of that phase (level: 0 loading, 1 playing) */
#define RAM_PLAYER      0x27   /* player whose turn it is: 0 or 1 */
#define RAM_LOOP        0x7F   /* 0 first loop, 1 second, 2 the real ending */
#define RAM_NAKED       0xAC   /* 0 with armour, 1 without it */
#define RAM_ARTHUR      0x0500 /* Arthur: in use; state in +3 (3 dying, 4 frog) */
#define RAM_ENEMIES     0x0880 /* 40 x 48 bytes: +0 in use, +2 kind, +3 state (2 killed), +21 class */
#define RAM_OBJECTS     0x1000 /* 30 x 32 bytes, things placed in the level: same fields */
#define RAM_DROPPED     0x1602 /* what the invisible spots drop: same fields */

#define MODE_DEMO       1
#define MODE_GAME       2

#define NUM_WEAPONS     5
#define NUM_LEVELS      7

/* Órdenes de la cola del juego (debug_push_command) */
#define CMD_DRAW_WEAPON 0x0800  /* redibuja el icono del arma */
#define CMD_DRAW_SCORE  0x0C00  /* redibuja puntuación y récord */

/* Bits de los puertos de entrada (activos a nivel bajo en la placa) */
enum { IN_RIGHT = 0x01, IN_LEFT = 0x02, IN_DOWN = 0x04, IN_UP = 0x08,
       IN_FIRE = 0x10, IN_JUMP = 0x20 };
enum { SYS_START1 = 0x01, SYS_START2 = 0x02, SYS_SERVICE = 0x20,
       SYS_COIN1 = 0x40, SYS_COIN2 = 0x80 };

#endif
