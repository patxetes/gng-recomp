/*
 * transfer.c - Cambiar de versión sin perder la partida (ver transfer.h).
 *
 * Todo lo que se toca está en las mismas direcciones en todas las versiones:
 *   $02 modo (1 demo, 2 partida), $23 créditos, $26 dos jugadores, $28 jugando,
 *   $60 vidas, $68-$6B puntuación (BCD), $71 intro terminada, $72 nivel,
 *   $63 vidas extra ya ganadas por puntos, $65 puntos de la siguiente
 *   (BCD, en decenas de millar), $73 arma, $81 punto de control,
 *   $D0-$D3 récord.
 * Órdenes de la cola del juego: 0c redibuja puntuación y récord, 08 el icono
 * del arma (las vidas se redibujan solas).
 */
#include <stdio.h>
#include <string.h>

#include "transfer.h"
#include "runtime.h"
#include "debug.h"
#include "version.h"
#include "gamevars.h"
#include "lang.h"

static int pending = -1;
static enum { ST_IDLE, ST_BOOT, ST_COIN, ST_START, ST_INTRO } st = ST_IDLE;
static int timer, total;
static uint8_t prev_lives, prev_level, prev_intro;

static struct {
    uint8_t level, checkpoint, lives, weapon, bonus, next_bonus;
    uint8_t score[4], top[4];
} carry;

static int playing(void) { return board.ram[RAM_MODE] == MODE_GAME && board.ram[RAM_PLAYING] == 1; }
static int one_player(void) { return board.ram[RAM_TWO_PLAYERS] == 0; }

int transfer_pending(void) { return pending; }
int transfer_busy(void) { return st != ST_IDLE; }
/* Unos 1000 frames de media entre arrancar, moneda, start y la intro */
int transfer_progress(void) { return st == ST_IDLE ? 100 : total >= 990 ? 99 : total / 10; }

int transfer_request(int version) {
    /* seguir la partida solo entre versiones de Ghosts'n Goblins */
    if (!version_is_gng() || gng_versions[version].hw != HW_GNG) return 0;
    if (st != ST_IDLE || !playing()) return 0;
    pending = version;
    prev_lives = board.ram[RAM_LIVES];
    prev_level = board.ram[RAM_LEVEL];
    return 1;
}

void transfer_cancel(void) { pending = -1; }

static void start_switch(int keep_game) {
    int v = pending;
    pending = -1;
    if (keep_game) {
        uint8_t *r = board.ram;
        memcpy(carry.score, r + RAM_SCORE, 4);
        memcpy(carry.top, r + RAM_TOP, 4);
        carry.lives = r[RAM_LIVES];
        carry.weapon = r[RAM_WEAPON];
        carry.bonus = r[RAM_BONUS_GIVEN];
        carry.next_bonus = r[RAM_NEXT_BONUS];
    }
    version_select(gng_versions[v].id);
    st = keep_game ? ST_BOOT : ST_IDLE;
    timer = total = 0;
    prev_intro = 0;
}

void transfer_inputs(void) {
    if (st == ST_IDLE) return;
    board.in_system = 0xFF;
    board.in_p1 = 0xFF;
    board.in_p2 = 0xFF;
    /* pulsaciones de 4 frames con 6 de descanso, como un monedero real */
    int press = (timer % 10) < 4;
    if (st == ST_COIN && press) board.in_system &= (uint8_t)~SYS_COIN1;
    if (st == ST_START && press) board.in_system &= (uint8_t)~SYS_START1;
}

int transfer_after_frame(void) {
    uint8_t *r = board.ram;
    if (st == ST_IDLE) {
        if (pending < 0) return 0;
        if (r[RAM_MODE] != MODE_GAME) {                     /* se acabó la partida: cambio normal */
            start_switch(0);
            debug_message(tr(TXT_MSG_VERSION_CHANGED));
            return 1;
        }
        if (!one_player()) return 0;            /* dos jugadores: esperar al final */
        if (r[RAM_LIVES] < prev_lives) {     /* Arthur ha muerto ($60 = vidas de reserva; 0 = la última) */
            carry.level = r[RAM_LEVEL];
            carry.checkpoint = r[RAM_CHECKPT];
            start_switch(1);
            return 1;
        }
        if (r[RAM_LEVEL] > prev_level) {                         /* nivel nuevo */
            carry.level = r[RAM_LEVEL];
            carry.checkpoint = 0;
            start_switch(1);
            return 1;
        }
        prev_lives = r[RAM_LIVES];
        prev_level = r[RAM_LEVEL];
        return 0;
    }

    timer++;
    if (++total > 6000) {                       /* no debería pasar: abandonar */
        st = ST_IDLE;
        debug_message(tr(TXT_MSG_TRANSFER_FAILED));
        return 0;
    }
    switch (st) {
    case ST_BOOT:                               /* esperar a la demo */
        if (r[RAM_MODE] == MODE_DEMO && timer > 30) { st = ST_COIN; timer = 0; }
        break;
    case ST_COIN:
        if (r[RAM_CREDITS + 1] > 0 && timer % 10 == 9) { st = ST_START; timer = 0; }
        break;
    case ST_START:
        if (playing() && timer % 10 == 9) { st = ST_INTRO; timer = 0; prev_intro = r[RAM_INTRO_DONE]; }
        break;
    case ST_INTRO:
        /* Al acabar la intro el juego prepara el nivel leyendo $72 y $81
           (como el selector de nivel del modo depuración) */
        if (playing() && prev_intro == 0 && r[RAM_INTRO_DONE] == 1) {
            r[RAM_LEVEL] = carry.level;
            r[RAM_CHECKPT] = carry.checkpoint;
            r[RAM_LIVES] = carry.lives;
            r[RAM_WEAPON] = carry.weapon;
            r[RAM_BONUS_GIVEN] = carry.bonus;            /* vidas extra ya dadas por puntos */
            r[RAM_NEXT_BONUS] = carry.next_bonus;       /* puntos de la siguiente (BCD, x10000) */
            memcpy(r + RAM_SCORE, carry.score, 4);
            /* récord: el mayor de los dos */
            if (memcmp(carry.top, r + RAM_TOP, 4) > 0) memcpy(r + RAM_TOP, carry.top, 4);
            debug_push_command(CMD_DRAW_SCORE);          /* redibujar puntuación y récord */
            debug_push_command(CMD_DRAW_WEAPON);         /* redibujar el icono del arma */
            st = ST_IDLE;
            char m[128];
            snprintf(m, sizeof m, tr(TXT_MSG_NOW), tr_version_name(version_index()));
            debug_message(m);
        }
        prev_intro = r[RAM_INTRO_DONE];
        break;
    default:
        break;
    }
    return 0;
}
