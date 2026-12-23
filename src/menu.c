/*
 * menu.c - Menú de configuración: DIP switches, sonido y vídeo.
 *
 * Los DIP switches se han comprobado uno a uno con la pantalla de test del
 * propio juego (DSW1 bit 6 a 0): vidas, dificultad ("LEVEL 0-3"), vida extra,
 * mueble ("UPRIGHT"/"TABLE"), sonido en la demo ("ATS") y las 16 tarifas.
 * El juego relee los interruptores en cada frame, así que los cambios valen
 * en el momento (vidas, vida extra y dificultad se notan en la siguiente
 * partida, porque se aplican al empezarla).
 */
#include <stdio.h>
#include <string.h>

#include "menu.h"
#include "config.h"
#include "video.h"
#include "runtime.h"
#include "gamevars.h"
#include "version.h"
#include "transfer.h"
#include "lang.h"
#include "scores.h"
#include "debug.h"
#include "replay.h"
#include "achievements.h"
#include "port_version.h"

int menu_visible;

/* ---- DIP switches ---------------------------------------------------- */

typedef struct {
    int reg;                    /* 1 o 2 */
    uint8_t mask;
    int n;
    uint8_t val[16];
    int name[16];               /* textos (TXT_...); 0 = usar lit[] o coins[] */
    int help[16];               /* ayuda de cada valor (o solo la [0] para todos) */
    const char *lit[16];        /* valores que no se traducen (números) */
    const uint8_t (*coins)[2];  /* tarifas: monedas y créditos */
} dip_t;

/* Tarifas de DSW1 en el orden del menú; {0,0} = partida libre */
static const uint8_t coin_table[16][2] = {
    {4,1}, {3,1}, {2,1}, {3,2}, {4,3}, {1,1}, {3,4}, {2,3}, {1,2}, {2,5},
    {1,3}, {1,4}, {1,5}, {1,6}, {1,7}, {0,0} };

static const dip_t DIP_LIVES = { 2, 0x03, 4, { 0x03, 0x02, 0x01, 0x00 },
    { 0 }, { TXT_H_LIVES }, { "3", "4", "5", "7" }, NULL };
static const dip_t DIP_DIFF = { 2, 0x60, 4, { 0x40, 0x60, 0x20, 0x00 },
    { TXT_DIFF_EASY, TXT_DIFF_NORMAL, TXT_DIFF_HARD, TXT_DIFF_HARDEST }, { TXT_H_DIFF }, { 0 }, NULL };
static const dip_t DIP_BONUS = { 2, 0x18, 4, { 0x18, 0x10, 0x08, 0x00 },
    { TXT_BONUS_0, TXT_BONUS_1, TXT_BONUS_2, TXT_BONUS_3 },
    { TXT_H_BONUS_0, TXT_H_BONUS_1, TXT_H_BONUS_2, TXT_H_BONUS_3 }, { 0 }, NULL };
static const dip_t DIP_COINS = { 1, 0x0F, 16,
    { 0x02, 0x05, 0x08, 0x04, 0x01, 0x0F, 0x03, 0x07, 0x0E, 0x06, 0x0D, 0x0C, 0x0B, 0x0A, 0x09, 0x00 },
    { 0 }, { TXT_H_COINS }, { 0 }, coin_table };
static const dip_t DIP_COINSLOT = { 1, 0x10, 2, { 0x10, 0x00 },
    { TXT_SLOT_1, TXT_SLOT_2 }, { TXT_H_COINSLOT }, { 0 }, NULL };
static const dip_t DIP_DEMO = { 1, 0x20, 2, { 0x00, 0x20 },
    { TXT_YES, TXT_NO }, { TXT_H_DEMO }, { 0 }, NULL };
static const dip_t DIP_CABINET = { 2, 0x04, 2, { 0x00, 0x04 },
    { TXT_CAB_UPRIGHT, TXT_CAB_TABLE }, { TXT_H_CABINET }, { 0 }, NULL };
static const dip_t DIP_FLIP = { 1, 0x80, 2, { 0x80, 0x00 },
    { TXT_NO, TXT_YES }, { TXT_H_FLIP }, { 0 }, NULL };
static const dip_t DIP_INVINCIBLE = { 2, 0x80, 2, { 0x80, 0x00 },
    { TXT_NO, TXT_YES }, { TXT_H_INVINCIBLE }, { 0 }, NULL };
static const dip_t DIP_TEST = { 1, 0x40, 2, { 0x40, 0x00 },
    { TXT_NO, TXT_YES }, { TXT_H_TEST }, { 0 }, NULL };

/* Diamond Run (registros 3 y 4 = sus DSW1 y DSW2; según el driver de MAME) */
static const uint8_t dr_coin_table[4][2] = { {1,1}, {2,1}, {3,1}, {4,1} };
static const dip_t DR_LIVES = { 3, 0x03, 4, { 0x00, 0x01, 0x02, 0x03 },
    { 0 }, { TXT_H_LIVES }, { "2", "3", "4", "5" }, NULL };
static const dip_t DR_COINS = { 3, 0x30, 4, { 0x00, 0x10, 0x20, 0x30 },
    { 0 }, { TXT_H_COINS }, { 0 }, dr_coin_table };
static const dip_t DR_ENERGY = { 4, 0x0F, 16,
    { 0x00, 0x01, 0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E, 0x0F },
    { 0 }, { TXT_H_ENERGY },
    { "-7", "-6", "-5", "-4", "-3", "-2", "-1", "0", "+1", "+2", "+3", "+4", "+5", "+6", "+7", "+8" }, NULL };

static const char *dip_text(const dip_t *d, int i, char *buf, size_t n) {
    if (d->coins) {
        if (!d->coins[i][0]) return tr(TXT_COINS_FREE);
        snprintf(buf, n, tr(TXT_COINS_FMT), d->coins[i][0], d->coins[i][1]);
        return buf;
    }
    return d->lit[i] ? d->lit[i] : tr(d->name[i]);
}

static uint8_t *dip_reg(const dip_t *d) {
    switch (d->reg) {
    case 1: return &cfg.dsw1;
    case 2: return &cfg.dsw2;
    case 3: return &cfg.dr_dsw1;
    default: return &cfg.dr_dsw2;
    }
}

static int dip_get(const dip_t *d) {
    uint8_t v = *dip_reg(d) & d->mask;
    for (int i = 0; i < d->n; i++)
        if (d->val[i] == v) return i;
    return 0;
}

static void dip_set(const dip_t *d, int i) {
    uint8_t *r = dip_reg(d);
    *r = (uint8_t)((*r & ~d->mask) | d->val[i]);
}

/* ---- Elementos del menú ---------------------------------------------- */

enum { T_VERSION, T_CPU, T_LANG, T_CTRL_PLAYER, T_CTRL, T_CTRL_DEFAULT, T_SUB, T_DIP, T_DEBUG, T_VOLUME, T_MUTE, T_STEREO, T_HQ, T_FORMAT, T_MARGINS, T_ASPECT, T_SCAN, T_CRT, T_CURVE, T_FULL,
       T_FACTORY, T_RESET, T_QUIT, T_BLANK, T_DBG, T_VSYNC, T_PADDBG, T_PADDBG_DEFAULT, T_DIRECT, T_REC, T_PLAY, T_HEADER, T_RECCOUNT, T_EXPORT, T_EXPFILT, T_LINK };
/* T_HEADER: título de una sección dentro de una página; T_BLANK con page = 1:
   hueco que solo sale con la depuración (separa la sección de estados) */
/* T_PADDBG: botón del mando de una acción de depuración; 'page' = PD_* de input.h */
enum { PD_PANEL_, PD_LIVES_, PD_TIME_, PD_GOD_, PD_WEAPON_, PD_DIAMOND_, PD_SAVE_, PD_LOAD_ };
/* T_DBG: elemento de la página DEPURACIÓN; 'page' dice cuál */
enum { DBG_LIVES, DBG_TIME, DBG_GOD, DBG_WEAPON, DBG_LEVEL, DBG_DIAMONDS, DBG_SAVE, DBG_LOAD, DBG_SLOT, DBG_FREECAM };

typedef struct {
    int type;
    int label;                  /* TXT_... */
    const dip_t *dip;
    int page;                   /* T_SUB: página a la que lleva */
} item_t;

typedef struct {
    int title;
    const item_t *items;
    int n;
} page_t;

/* Principal: lo de la placa (versión, partida, récords) y SISTEMA, que es
   lo que añade el port (sonido, vídeo, controles, procesador, idioma) */
static const item_t main_items[] = {
    { T_VERSION, TXT_MENU_VERSION, NULL, 0 },
    { T_SUB, TXT_MENU_GAME, NULL, 1 },
    { T_SUB, TXT_MENU_GAME, NULL, 7 },      /* la de Diamond Run */
    { T_SUB, TXT_MENU_SYSTEM, NULL, 6 },
    { T_SUB, TXT_MENU_SCORES, NULL, 5 },
    { T_SUB, TXT_NONE, NULL, 12 },          /* achievements, only if they are on */
    { T_SUB, TXT_MENU_STATES, NULL, 10 },   /* estados guardados y grabaciones */
    { T_SUB, TXT_ITEM_DEBUG, NULL, 8 },     /* solo con el modo depuración */
    { T_SUB, TXT_MENU_ABOUT, NULL, 11 },
    { T_BLANK, 0, NULL, 0 },                /* sets the two below apart */
    { T_RESET, TXT_MENU_RESET, NULL, 0 },
    { T_QUIT, TXT_MENU_QUIT, NULL, 0 },
};
static const item_t system_items[] = {
    { T_SUB, TXT_MENU_SOUND, NULL, 2 },
    { T_SUB, TXT_MENU_VIDEO, NULL, 3 },
    { T_SUB, TXT_MENU_CONTROLS, NULL, 4 },
    { T_CPU, TXT_MENU_CPU, NULL, 0 },
    { T_LANG, TXT_MENU_LANGUAGE, NULL, 0 },
    { T_DIRECT, TXT_ITEM_DIRECT, NULL, 0 },
};
/* ESTADOS Y GRABACIONES: los estados solo con la depuración (son un truco); las
   grabaciones, siempre */
static const item_t states_items[] = {
    { T_HEADER, TXT_SEC_STATES, NULL, 0 },
    { T_DBG, TXT_DBG_SLOT, NULL, DBG_SLOT },
    { T_DBG, TXT_DBG_SAVE, NULL, DBG_SAVE },
    { T_DBG, TXT_DBG_LOAD, NULL, DBG_LOAD },
    { T_BLANK, 0, NULL, 1 },
    { T_HEADER, TXT_SEC_VIDEOS, NULL, 0 },
    { T_REC, TXT_ITEM_REC, NULL, 0 },
    { T_PLAY, TXT_ITEM_PLAY, NULL, 0 },
    { T_EXPORT, TXT_ITEM_EXPORT, NULL, 0 },
    { T_EXPFILT, TXT_ITEM_EXPFILT, NULL, 0 },
    { T_RECCOUNT, TXT_ITEM_RECCOUNT, NULL, 0 },
};
static const item_t game_items[] = {
    { T_DIP, TXT_DIP_LIVES, &DIP_LIVES, 0 },
    { T_DIP, TXT_DIP_DIFF, &DIP_DIFF, 0 },
    { T_DIP, TXT_DIP_BONUS, &DIP_BONUS, 0 },
    { T_DIP, TXT_DIP_COINS, &DIP_COINS, 0 },
    { T_DIP, TXT_DIP_COINSLOT, &DIP_COINSLOT, 0 },
    { T_DIP, TXT_DIP_DEMO, &DIP_DEMO, 0 },
    { T_DIP, TXT_DIP_CABINET, &DIP_CABINET, 0 },
    { T_DIP, TXT_DIP_FLIP, &DIP_FLIP, 0 },
    { T_DIP, TXT_DIP_TEST, &DIP_TEST, 0 },
    { T_DEBUG, TXT_ITEM_DEBUG, NULL, 0 },
    { T_DIP, TXT_DIP_INVINCIBLE, &DIP_INVINCIBLE, 0 },     /* solo si la placa lo tiene */
};
static const item_t dr_game_items[] = {
    { T_DIP, TXT_DIP_LIVES, &DR_LIVES, 0 },
    { T_DIP, TXT_DIP_ENERGY, &DR_ENERGY, 0 },
    { T_DIP, TXT_DIP_COINS, &DR_COINS, 0 },
    { T_DEBUG, TXT_ITEM_DEBUG, NULL, 0 },
};
static const item_t debug_items[] = {
    { T_DBG, TXT_DBG_LIVES, NULL, DBG_LIVES },
    { T_DBG, TXT_DBG_TIME, NULL, DBG_TIME },
    { T_DBG, TXT_MSG_GOD, NULL, DBG_GOD },
    { T_DBG, TXT_DBG_WEAPON, NULL, DBG_WEAPON },
    { T_DBG, TXT_DBG_LEVEL, NULL, DBG_LEVEL },
    { T_DBG, TXT_DBG_DIAMONDS, NULL, DBG_DIAMONDS },
    { T_DBG, TXT_DBG_FREECAM, NULL, DBG_FREECAM },
    { T_BLANK, 0, NULL, 0 },
    { T_SUB, TXT_DBG_PAD_BUTTONS, NULL, 9 },
};
static const item_t paddbg_items[] = {
    { T_PADDBG, TXT_DBG_PANEL, NULL, PD_PANEL_ },
    { T_PADDBG, TXT_DBG_LIVES, NULL, PD_LIVES_ },
    { T_PADDBG, TXT_DBG_TIME, NULL, PD_TIME_ },
    { T_PADDBG, TXT_MSG_GOD, NULL, PD_GOD_ },
    { T_PADDBG, TXT_DBG_WEAPON, NULL, PD_WEAPON_ },
    { T_PADDBG, TXT_DBG_DIAMONDS, NULL, PD_DIAMOND_ },
    { T_PADDBG, TXT_DBG_SAVE, NULL, PD_SAVE_ },
    { T_PADDBG, TXT_DBG_LOAD, NULL, PD_LOAD_ },
    { T_BLANK, 0, NULL, 0 },
    { T_PADDBG_DEFAULT, TXT_CTRL_DEFAULT, NULL, 0 },
};
static const item_t sound_items[] = {
    { T_VOLUME, TXT_ITEM_VOLUME, NULL, 0 },
    { T_MUTE, TXT_ITEM_MUTE, NULL, 0 },
    { T_STEREO, TXT_ITEM_STEREO, NULL, 0 },
    { T_HQ, TXT_ITEM_HQ, NULL, 0 },
};
static const item_t video_items[] = {
    { T_FORMAT, TXT_ITEM_FORMAT, NULL, 0 },
    { T_MARGINS, TXT_ITEM_MARGINS, NULL, 0 },
    { T_ASPECT, TXT_ITEM_ASPECT, NULL, 0 },
    { T_SCAN, TXT_ITEM_SCAN, NULL, 0 },
    { T_CRT, TXT_ITEM_CRT, NULL, 0 },
    { T_CURVE, TXT_ITEM_CURVE, NULL, 0 },
    { T_FULL, TXT_ITEM_FULL, NULL, 0 },
    { T_VSYNC, TXT_ITEM_VSYNC, NULL, 0 },
};
/* Controles: el campo page es la acción (ACT_* de input.h) */
static const item_t control_items[] = {
    { T_CTRL_PLAYER, TXT_CTRL_PLAYER, NULL, 0 },
    { T_CTRL, TXT_ACT_UP, NULL, 0 },
    { T_CTRL, TXT_ACT_DOWN, NULL, 1 },
    { T_CTRL, TXT_ACT_LEFT, NULL, 2 },
    { T_CTRL, TXT_ACT_RIGHT, NULL, 3 },
    { T_CTRL, TXT_ACT_FIRE, NULL, 4 },
    { T_CTRL, TXT_ACT_JUMP, NULL, 5 },
    { T_CTRL, TXT_ACT_START, NULL, 6 },
    { T_CTRL, TXT_ACT_COIN, NULL, 7 },
    { T_CTRL_DEFAULT, TXT_CTRL_DEFAULT, NULL, 0 },
};
/* La página de puntuaciones no tiene opciones: se dibuja aparte */
static const item_t score_items[] = {
    { T_BLANK, 0, NULL, 0 },
};
/* About: the texts are drawn apart; the only entry is the link */
static const item_t about_items[] = {
    { T_LINK, 0, NULL, 0 },
};
#define N(a) ((int)(sizeof a / sizeof a[0]))
static const page_t pages[] = {
    { TXT_TITLE_MAIN, main_items, N(main_items) },
    { TXT_MENU_GAME, game_items, N(game_items) },
    { TXT_MENU_SOUND, sound_items, N(sound_items) },
    { TXT_MENU_VIDEO, video_items, N(video_items) },
    { TXT_MENU_CONTROLS, control_items, N(control_items) },
    { TXT_MENU_SCORES, score_items, N(score_items) },
    { TXT_MENU_SYSTEM, system_items, N(system_items) },
    { TXT_MENU_GAME, dr_game_items, N(dr_game_items) },
    { TXT_ITEM_DEBUG, debug_items, N(debug_items) },
    { TXT_DBG_PAD_BUTTONS, paddbg_items, N(paddbg_items) },
    { TXT_MENU_STATES, states_items, N(states_items) },
    { TXT_MENU_ABOUT, about_items, N(about_items) },
    { TXT_NONE, score_items, N(score_items) },      /* achievements: drawn apart */
};
#define PAGE_GAME   1
#define PAGE_SCORES 5
#define PAGE_DR_GAME 7
#define PAGE_DEBUG 8
#define PAGE_PADDBG 9
#define PAGE_ABOUT 11
#define PAGE_ACH 12
#define IS_GAME_PAGE(p) ((p) == PAGE_GAME || (p) == PAGE_DR_GAME)
#define NPAGES N(pages)
/* A dónde vuelve Esc desde cada página */
static const int parent[] = { 0, 0, 6, 6, 6, 0, 0, 0, 0, PAGE_DEBUG, 0, 0, 0 };

static int page;                    /* 0 = menú principal */
static int sel_of[N(pages)] = { 1 };       /* elemento elegido en cada página */
static int ctrl_player;             /* página de controles: jugador 0/1 */
static int capturing;               /* esperando una tecla o botón */
static int score_filter = -2;       /* -1 todas; si no, índice de versión (-2: la actual) */

const char *(*menu_binding_text)(int, int, char *, size_t);
int menu_capturing(int *player, int *act) {
    if (!capturing || page == PAGE_PADDBG) return 0;
    *player = ctrl_player;
    *act = pages[page].items[sel_of[page]].page;
    return 1;
}
void menu_capture_done(void) { capturing = 0; }
int menu_paddbg_capturing(int *a) {
    if (!capturing || page != PAGE_PADDBG) return 0;
    *a = pages[page].items[sel_of[page]].page;
    return 1;
}
const char *(*menu_paddbg_text)(int);
int menu_ctrl_player(void) { return ctrl_player; }
static int pending = -1;            /* versión elegida con las flechas, sin cargar aún */

/* La versión que se ve en el menú: la pendiente de cambio, o la que está en marcha */
static int shown_version(void) {
    return transfer_pending() >= 0 ? transfer_pending() : version_index();
}
#define SEL sel_of[page]
#define CUR (&pages[page].items[SEL])

/* Opciones que solo existen en algunas placas */
static int available(const item_t *it) {
    if (it->type == T_SUB && it->page == PAGE_GAME && !version_is_gng()) return 0;
    if (it->type == T_SUB && it->page == PAGE_DR_GAME && version_cur()->hw != HW_DIAMRUN) return 0;
    if (it->type == T_SUB && it->page == PAGE_DEBUG && !cfg.debug) return 0;
    if (it->type == T_SUB && it->page == PAGE_ACH && !ach_visible()) return 0;
    /* estados guardados: con la depuración, en los juegos que la tienen */
    int states = cfg.debug && (version_is_gng() || version_cur()->hw == HW_DIAMRUN);
    if (!states && ((it->type == T_HEADER && it->label == TXT_SEC_STATES) ||
                    (it->type == T_BLANK && it->page == 1) ||
                    (it->type == T_DBG && (it->page == DBG_SLOT || it->page == DBG_SAVE || it->page == DBG_LOAD))))
        return 0;
    if (it->type == T_DBG && (it->page == DBG_WEAPON || it->page == DBG_FREECAM) && !version_is_gng()) return 0;
    if (it->type == T_DBG && it->page == DBG_DIAMONDS && version_cur()->hw != HW_DIAMRUN) return 0;
    if (it->type == T_PADDBG && it->page == PD_WEAPON_ && !version_is_gng()) return 0;
    if (it->type == T_PADDBG && it->page == PD_DIAMOND_ && version_cur()->hw != HW_DIAMRUN) return 0;
    return it->dip != &DIP_INVINCIBLE || version_cur()->invincible;
}

/* Versiones ocultas: no salen al recorrer la lista salvo la que está en marcha */
static int listed(int v) { return !gng_versions[v].hidden || v == version_index(); }
static int next_listed(int v, int d) {
    for (int k = 0; k < gng_nversions; k++) {
        v = (v + d + gng_nversions) % gng_nversions;
        if (listed(v)) break;
    }
    return v;
}
static int selectable(const item_t *it) {
    return it->type != T_BLANK && it->type != T_HEADER && it->type != T_RECCOUNT && available(it);
}

const char *(*menu_slot_text)(int);
int (*menu_rec_count)(void);
const char *(*menu_rec_label)(int);
const char *(*menu_rec_info)(int);
static int rec_sel;                     /* grabación elegida (0 = la más nueva) */
int menu_rec_selected(void) { return rec_sel; }

void menu_open(void) {
    ach_page_open();
    rec_sel = 0;
    menu_visible = 1;
    page = 0;
    capturing = 0;
    score_filter = -2;
    pending = shown_version();
}

static int is_action(int t) {
    return t == T_SUB || t == T_FACTORY || t == T_RESET || t == T_QUIT || t == T_CTRL || t == T_CTRL_DEFAULT ||
           t == T_PADDBG || t == T_PADDBG_DEFAULT || t == T_REC || t == T_PLAY || t == T_EXPORT || t == T_LINK;
}

void (*menu_debug_action)(int);

/* Página DEPURACIÓN: ◄ ► o Intro hacen lo mismo que la tecla o el gatillo */
static int debug_change(int sub, int dir) {
    static const int act[] = { DA_LIVES, DA_TIME, DA_GOD, DA_WEAPON, -1, -1, DA_SAVE, DA_LOAD, -1, DA_FREECAM };
    if (!menu_debug_action) return 0;
    if (sub == DBG_LEVEL) menu_debug_action(dir > 0 ? DA_LEVEL_UP : DA_LEVEL_DOWN);
    else if (sub == DBG_DIAMONDS) menu_debug_action(dir > 0 ? DA_DIAM_TAKE : DA_DIAM_GIVE);
    else if (sub == DBG_SLOT) menu_debug_action(dir > 0 ? DA_SLOT_NEXT : DA_SLOT_PREV);
    else if (sub == DBG_SAVE || sub == DBG_LOAD) {     /* se cierra el menú para ver el aviso */
        if (dir < 0) return 0;
        menu_debug_action(act[sub]);
        menu_visible = 0;
        return MENU_CLOSED;
    }
    else menu_debug_action(act[sub]);
    return 0;
}

static int change(int dir) {
    const item_t *it = CUR;
    switch (it->type) {
    case T_DIP: {
        int n = it->dip->n;
        dip_set(it->dip, (dip_get(it->dip) + dir + n) % n);
        return it->dip == &DIP_TEST ? MENU_RESET : 0;
    }
    case T_DEBUG: cfg.debug = !cfg.debug; return MENU_DEBUG;
    case T_VOLUME:
        cfg.volume += dir * 10;
        if (cfg.volume < 0) cfg.volume = 0;
        if (cfg.volume > 100) cfg.volume = 100;
        if (cfg.volume > 0) cfg.mute = 0;
        return 0;
    case T_MUTE: cfg.mute = !cfg.mute; return 0;
    case T_STEREO: cfg.stereo = (cfg.stereo + dir + 3) % 3; return MENU_SOUND;
    case T_HQ: cfg.hq_sound = !cfg.hq_sound; return MENU_SOUND;
    case T_FORMAT: cfg.wide = !cfg.wide; (void)dir; return 0;
    case T_MARGINS: {           /* placa / ampliados / corregidos */
        int m = cfg.wide_original ? 0 : cfg.wide_fix ? 2 : 1;
        m = (m + dir + 3) % 3;
        cfg.wide_original = m == 0;
        cfg.wide_fix = m == 2;
        return 0;
    }
    case T_ASPECT: cfg.aspect43 = !cfg.aspect43; return 0;
    case T_SCAN: cfg.scanlines = (cfg.scanlines + dir + 3) % 3; return 0;
    case T_CRT: cfg.crt = (cfg.crt + dir + 3) % 3; return 0;
    case T_CURVE: cfg.crt_curve = (cfg.crt_curve + dir + 4) % 4; return 0;
    case T_FULL: cfg.fullscreen = !cfg.fullscreen; cfg.fullscreen_once = 0; return MENU_VIDEO;
    case T_DBG: return debug_change(it->page, dir);
    case T_VSYNC: cfg.vsync = !cfg.vsync; return MENU_VSYNC;
    case T_DIRECT: cfg.direct_start = !cfg.direct_start; return 0;
    case T_EXPFILT: cfg.export_filters = !cfg.export_filters; return 0;
    case T_PLAY: {
        int n = menu_rec_count ? menu_rec_count() : 0;
        if (n) rec_sel = (rec_sel + dir + n) % n;
        return 0;
    }
    }
    return 0;
}

/* El idioma cambia al momento */
static int next_language(int dir) {
    int n = lang_count(), i = (lang_current() + dir + n) % n;
    lang_select(lang_code(i));
    snprintf(cfg.language, sizeof cfg.language, "%s", lang_code(i));
    return MENU_LANGUAGE;
}

/* Si el elemento marcado no existe en esta placa (p.ej. la PARTIDA de
   Ghosts'n Goblins con Diamond Run), pasar al siguiente que sí */
static void fix_sel(void) {
    const page_t *pg = &pages[page];
    for (int k = 0; k < pg->n && !selectable(CUR); k++) SEL = (SEL + 1) % pg->n;
}

int menu_key(int key) {
    fix_sel();
    const page_t *pg = &pages[page];
    int t = CUR->type;
    if (capturing) return 0;
    if (page == PAGE_SCORES) {              /* puntuaciones: elegir versión o volver */
        if (score_filter == -2) score_filter = version_index();
        if (key == MK_LEFT || key == MK_RIGHT) {
            int d = key == MK_RIGHT ? 1 : -1, nf = gng_nversions + 1;
            do score_filter = (score_filter + 1 + d + nf) % nf - 1;
            while (score_filter >= 0 && gng_versions[score_filter].hw != HW_GNG);
            return 0;
        }
        if (key == MK_UP || key == MK_DOWN || key == MK_OK) return 0;
    }
    if (page == PAGE_ACH && ach_page_key(key)) return 0;
    switch (key) {
    case MK_UP:
        do SEL = (SEL + pg->n - 1) % pg->n; while (!selectable(CUR));
        return 0;
    case MK_DOWN:
        do SEL = (SEL + 1) % pg->n; while (!selectable(CUR));
        return 0;
    case MK_LEFT:
    case MK_RIGHT:
        if (t == T_VERSION) {       /* elegir; se carga con Enter */
            pending = next_listed(pending, key == MK_RIGHT ? 1 : -1);
            return 0;
        }
        if (t == T_CPU) { cfg.fast_cpu = !cfg.fast_cpu; return MENU_CPU; }
        if (t == T_LANG) return next_language(key == MK_RIGHT ? 1 : -1);
        if (t == T_CTRL_PLAYER) { ctrl_player ^= 1; return 0; }
        if (t == T_PLAY) return change(key == MK_RIGHT ? 1 : -1);   /* elegir grabación */
        if ((t == T_DBG && (CUR->page == DBG_SAVE || CUR->page == DBG_LOAD)) || t == T_EXPORT) return 0;   /* guardar, cargar y exportar: solo con Intro */
        if (key == MK_RIGHT) break;
        if (page && is_action(t)) return 0;
        if (!page) return 0;
        return change(-1);
    }
    switch (key) {
    case MK_RIGHT:
        if (t == T_SUB) { page = CUR->page; if (!selectable(CUR)) SEL = 0; return 0; }
        return is_action(t) ? 0 : change(+1);
    case MK_OK:
        if (t == T_VERSION) {
            if (pending == version_index() && transfer_pending() < 0) return 0;
            snprintf(cfg.version, sizeof cfg.version, "%s", gng_versions[pending].id);
            return MENU_VERSION;
        }
        if (t == T_SUB) { page = CUR->page; if (!selectable(CUR)) SEL = 0; return 0; }
        if (t == T_CPU) { cfg.fast_cpu = !cfg.fast_cpu; return MENU_CPU; }
        if (t == T_LANG) return next_language(1);
        if (t == T_CTRL_PLAYER) { ctrl_player ^= 1; return 0; }
        if (t == T_CTRL || t == T_PADDBG) { capturing = 1; return 0; }
        if (t == T_PADDBG_DEFAULT) return MENU_PADDBG_DEFAULT | MENU_CONTROLS;
        if (t == T_CTRL_DEFAULT) return MENU_CTRL_DEFAULT | MENU_CONTROLS;
        if (t == T_RESET) { menu_visible = 0; return MENU_RESET | MENU_CLOSED; }
        if (t == T_REC) { menu_visible = 0; return MENU_REC | MENU_CLOSED; }
        if (t == T_PLAY) {
            if (rec_mode != REC_PLAYING && (!menu_rec_count || !menu_rec_count())) return 0;
            menu_visible = 0;
            return MENU_PLAY | MENU_CLOSED;
        }
        if (t == T_EXPORT) {            /* la elegida en VER */
            if (!menu_rec_count || !menu_rec_count()) return 0;
            menu_visible = 0;
            return MENU_EXPORT | MENU_CLOSED;
        }
        if (t == T_DBG && CUR->page == DBG_SLOT) {     /* Intro en RANURA: cargarla */
            if (menu_debug_action) menu_debug_action(DA_LOAD);
            menu_visible = 0;
            return MENU_CLOSED;
        }
        if (t == T_QUIT) return MENU_QUIT | MENU_CLOSED;
        if (t == T_LINK) return MENU_LINK;
        return change(+1);
    case MK_FACTORY:            /* página PARTIDA: interruptores de fábrica */
        if (page == PAGE_DR_GAME) {
            cfg.dr_dsw1 = DR_DSW1_DEFAULT;
            cfg.dr_dsw2 = DR_DSW2_DEFAULT;
            return 0;
        }
        if (page == PAGE_GAME) {
            int test_was_on = !(cfg.dsw1 & 0x40);
            cfg.dsw1 = DSW1_DEFAULT;
            cfg.dsw2 = DSW2_DEFAULT;
            return test_was_on ? MENU_RESET : 0;
        }
        return 0;
    case MK_BACK:
        if (page) { page = parent[page]; return 0; }
        pending = shown_version();
        menu_visible = 0;
        return MENU_CLOSED;
    case MK_CLOSE:
        pending = shown_version();
        menu_visible = 0;
        return MENU_CLOSED;
    }
    return 0;
}

/* ---- Dibujo ----------------------------------------------------------- */

#define C_TITLE  0xFF5040
#define C_HEADER 0x40A0FF
#define C_LABEL  0xF0C020
#define C_VALUE  0xFFFFFF
#define C_DIM    0x909090
#define C_BAR    0x302070

static void row_fill(uint32_t *fb, int row, uint32_t rgb) {
    for (int y = row * 8 - 1; y < row * 8 + 9; y++)
        if (y >= 0 && y < SCREEN_H)
            for (int x = 4; x < SCREEN_W - 4; x++) fb[y * SCREEN_W + x] = rgb;
}

static void center(uint32_t *fb, int row, const char *s, uint32_t rgb) {
    video_text(fb, (32 - video_text_len(s)) / 2, row, s, rgb);
}

/* Página de puntuaciones: las 10 mejores de una versión o de todas */
static void draw_scores(uint32_t *fb) {
    if (score_filter == -2) score_filter = version_index();
    const char *vid = score_filter < 0 ? NULL : gng_versions[score_filter].id;
    char s[64];
    snprintf(s, sizeof s, "< %s >", score_filter < 0 ? tr(TXT_SCORES_ALL) : tr_version_name(score_filter));
    center(fb, 1, s, C_TITLE);
    const score_t *l[10];
    int k = scores_list(vid, l, 10);
    if (!k) center(fb, 12, tr(TXT_SCORES_EMPTY), C_DIM);
    for (int i = 0; i < k; i++) {
        char fl[4] = "", *p = fl;
        if (l[i]->flags & SCORE_TRICKS) *p++ = 'T';
        if (l[i]->flags & SCORE_FAST) *p++ = 'R';
        if (l[i]->flags & SCORE_VERSION) *p++ = 'V';
        *p = 0;
        uint32_t c = (l[i]->flags & SCORE_TRICKS) ? C_DIM : (i == 0 ? C_LABEL : C_VALUE);
        int row = 5 + i * 2;
        snprintf(s, sizeof s, "%2d", i + 1);           video_text(fb, 1, row, s, c);
        snprintf(s, sizeof s, "%.9s", l[i]->name);     video_text(fb, 4, row, s, c);
        snprintf(s, sizeof s, "%7u", l[i]->score);     video_text(fb, 14, row, s, c);
        snprintf(s, sizeof s, "%d", l[i]->level);      video_text(fb, 23, row, s, c);
        video_text(fb, 27, row, fl, c);
    }
    if (k) {                                        /* cabecera de las columnas */
        video_text(fb, 22, 3, tr(TXT_SC_STAGE), C_HEADER);
        video_text(fb, 27, 3, tr(TXT_SC_FLAGS), C_HEADER);
    }
    center(fb, 25, tr(TXT_H_SCORES), C_HEADER);
    center(fb, 27, tr(TXT_FOOT_SCORES), C_DIM);
}

/* About page: what this is, which version and which kind of build */
static void draw_about(uint32_t *fb) {
    char s[64];
    center(fb, 4, "GNG-RECOMP", C_LABEL);
    snprintf(s, sizeof s, tr(TXT_ABOUT_VERSION), PORT_VERSION);
    center(fb, 6, s, C_VALUE);
#ifdef GNG_ENGINE
    center(fb, 8, tr(TXT_ABOUT_ENGINE), C_VALUE);
#else
    center(fb, 8, tr(TXT_ABOUT_NORMAL), C_VALUE);
#endif
    center(fb, 11, tr(TXT_ABOUT_TEXT_1), C_DIM);
    center(fb, 13, tr(TXT_ABOUT_TEXT_2), C_DIM);
    center(fb, 15, tr(TXT_ABOUT_TEXT_3), C_DIM);
    center(fb, 18, tr(TXT_ABOUT_LICENSE), C_DIM);
    row_fill(fb, 21, C_BAR);
    center(fb, 21, PORT_URL_TEXT, C_VALUE);
}

static const char *yes_no(int v) { return tr(v ? TXT_YES : TXT_NO); }

static const char *value_text(const item_t *it, char *buf, size_t n) {
    switch (it->type) {
    case T_DIP: return dip_text(it->dip, dip_get(it->dip), buf, n);
    case T_DEBUG: return yes_no(cfg.debug);
    case T_VOLUME: snprintf(buf, n, "%d%%", cfg.volume); return buf;
    case T_MUTE: return yes_no(cfg.mute);
    case T_STEREO: return tr(cfg.stereo == 0 ? TXT_STEREO_MONO : cfg.stereo == 1 ? TXT_STEREO_ON : TXT_STEREO_WIDE);
    case T_HQ: return tr(cfg.hq_sound ? TXT_HQ_HIGH : TXT_HQ_NORMAL);
    case T_FORMAT: return tr(cfg.wide ? TXT_FMT_WIDE : TXT_FMT_43);
    case T_MARGINS: return tr(cfg.wide_original ? TXT_MARG_BOARD : cfg.wide_fix ? TXT_MARG_FIX : TXT_MARG_WIDE);
    case T_ASPECT: return tr(cfg.aspect43 ? TXT_ASPECT_43 : TXT_ASPECT_SQUARE);
    case T_SCAN: return cfg.scanlines == 0 ? tr(TXT_NO) : tr(cfg.scanlines == 1 ? TXT_SCAN_SOFT : TXT_SCAN_STRONG);
    case T_CRT: return cfg.crt == 0 ? tr(TXT_NO) : tr(cfg.crt == 1 ? TXT_CRT_SOFT : TXT_CRT_STRONG);
    case T_CURVE: return tr(cfg.crt_curve == 0 ? TXT_NO : cfg.crt_curve == 1 ? TXT_CURVE_LOW :
                            cfg.crt_curve == 2 ? TXT_CURVE_MID : TXT_CURVE_HIGH);
    case T_FULL: return yes_no(cfg.fullscreen);
    case T_VSYNC: return yes_no(cfg.vsync);
    case T_DIRECT: return yes_no(cfg.direct_start);
    case T_REC: return yes_no(rec_mode == REC_RECORDING);
    case T_PLAY: {
        int n = menu_rec_count ? menu_rec_count() : 0;
        if (rec_sel >= n) rec_sel = 0;
        return n ? menu_rec_label(rec_sel) : "-";
    }
    case T_RECCOUNT: snprintf(buf, n, "%d", menu_rec_count ? menu_rec_count() : 0); return buf;
    case T_EXPORT: return "";
    case T_EXPFILT: return yes_no(cfg.export_filters);
    case T_PADDBG: return menu_paddbg_text ? menu_paddbg_text(it->page) : "";
    case T_DBG:
        switch (it->page) {
        case DBG_LIVES: return yes_no(dbg.inf_lives);
        case DBG_TIME: return yes_no(dbg.freeze_time);
        case DBG_GOD: return yes_no(dbg.god);
        case DBG_FREECAM: return yes_no(dbg.free_cam);
        case DBG_WEAPON:            /* la pedida, si aún no se ha puesto (juego parado) */
            if (board.ram[0x02] != 2) return "-";
            return debug_weapon_name(dbg.weapon_req >= 0 ? dbg.weapon_req : board.ram[RAM_WEAPON]);
        case DBG_LEVEL: snprintf(buf, n, "%d", dbg.start_level + 1); return buf;
        case DBG_DIAMONDS: snprintf(buf, n, "%d", board.ram[0x1000] * 10 + board.ram[0x1001]); return buf;
        case DBG_SLOT: return menu_slot_text ? menu_slot_text(0) : "";
        }
        return "";
    case T_VERSION: return tr_version_name(pending);
    case T_CPU: return tr(cfg.fast_cpu ? TXT_CPU_FAST : TXT_CPU_ORIGINAL);
    case T_LANG: return lang_name(lang_current());
    case T_CTRL_PLAYER: return ctrl_player ? "2" : "1";
    case T_CTRL: return menu_binding_text ? menu_binding_text(ctrl_player, it->page, buf, n) : "";
    }
    return "";
}

static int help_id(const item_t *it) {
    switch (it->type) {
    case T_DIP: {
        int i = dip_get(it->dip);
        return it->dip->help[i] ? it->dip->help[i] : it->dip->help[0];
    }
    case T_DEBUG: return version_cur()->hw == HW_DIAMRUN ? TXT_H_DEBUG_DR : TXT_H_DEBUG;
    case T_CPU: return cfg.fast_cpu ? TXT_H_CPU_FAST : TXT_H_CPU_ORIGINAL;
    case T_VERSION:
        if (transfer_pending() >= 0 && pending == transfer_pending()) return TXT_H_VER_PENDING;
        if (pending != version_index())
            return board.ram[RAM_MODE] == MODE_GAME ? TXT_H_VER_CONTINUE : TXT_H_VER_LOAD;
        return transfer_pending() >= 0 ? TXT_H_VER_CANCEL : TXT_NONE;
    case T_SUB: return (it->page == 1 || it->page == 7) ? TXT_H_SUB_GAME : it->page == 2 ? TXT_H_SUB_SOUND :
                       it->page == 3 ? TXT_H_SUB_VIDEO : it->page == 4 ? TXT_H_SUB_CONTROLS :
                       it->page == 6 ? TXT_H_SUB_SYSTEM : it->page == 8 ? TXT_H_SUB_DEBUG :
                       it->page == PAGE_PADDBG ? TXT_H_SUB_PADDBG :
                       it->page == 10 ? TXT_H_SUB_STATES :
                       it->page == PAGE_ABOUT ? TXT_H_SUB_ABOUT : TXT_H_SUB_SCORES;
    case T_VOLUME: return TXT_H_VOLUME;
    case T_MUTE: return TXT_H_MUTE;
    case T_STEREO: return cfg.stereo == 0 ? TXT_H_STEREO_MONO : cfg.stereo == 1 ? TXT_H_STEREO_ON : TXT_H_STEREO_WIDE;
    case T_HQ: return cfg.hq_sound ? TXT_H_HQ_HIGH : TXT_H_HQ_NORMAL;
    case T_FORMAT: return cfg.wide ? TXT_H_FMT_WIDE : TXT_H_FMT_43;
    case T_MARGINS: return cfg.wide_original ? TXT_H_MARG_BOARD : cfg.wide_fix ? TXT_H_MARG_FIX : TXT_H_MARG_WIDE;
    case T_ASPECT: return TXT_H_ASPECT;
    case T_SCAN: return TXT_H_SCAN;
    case T_CRT: return TXT_H_SCAN_CRT;
    case T_CURVE: return TXT_H_CURVE;
    case T_FULL: return TXT_H_FULL;
    case T_VSYNC: return TXT_H_VSYNC;
    case T_DIRECT: return cfg.direct_start ? TXT_H_DIRECT_ON : TXT_H_DIRECT_OFF;
    case T_EXPORT: return TXT_H_EXPORT;
    case T_EXPFILT: return cfg.export_filters ? TXT_H_EXPFILT_ON : TXT_H_EXPFILT_OFF;
    case T_REC: return rec_mode == REC_RECORDING ? TXT_H_REC_ON : TXT_H_REC_OFF;
    case T_PLAY: return rec_mode == REC_PLAYING ? TXT_H_PLAY_ON : TXT_H_PLAY;
    case T_PADDBG: return capturing ? TXT_H_PADDBG_CAPTURE : TXT_H_PADDBG;
    case T_PADDBG_DEFAULT: return TXT_H_PADDBG_DEFAULT;
    case T_DBG: {
        static const int h[] = { TXT_H_DBG_LIVES, TXT_H_DBG_TIME, TXT_H_DBG_GOD, TXT_H_DBG_WEAPON,
                                 TXT_H_DBG_LEVEL, TXT_H_DBG_DIAMONDS, TXT_H_DBG_SAVE, TXT_H_DBG_LOAD, TXT_NONE,
                                 TXT_H_DBG_FREECAM };
        if (version_cur()->hw == HW_DIAMRUN && it->page == DBG_TIME) return TXT_H_DBG_ENERGY;
        return h[it->page];
    }
    case T_FACTORY: return TXT_H_FACTORY;
    case T_LANG: return TXT_H_LANGUAGE;
    case T_CTRL_PLAYER: return TXT_H_CTRL_PLAYER;
    case T_CTRL: return capturing ? TXT_H_CTRL_CAPTURE : TXT_H_CTRL;
    case T_CTRL_DEFAULT: return TXT_H_CTRL_DEFAULT;
    case T_RESET: return transfer_pending() >= 0 ? TXT_H_RESET_PENDING : TXT_H_RESET;
    case T_QUIT: return TXT_H_QUIT;
    case T_LINK: return TXT_H_ABOUT_LINK;
    }
    return TXT_NONE;
}

static const char *help_text(const item_t *it) {
    if (it->type == T_SUB && it->page == PAGE_ACH) return ach_menu_help();
    int id = help_id(it);
    /* versión sin cambios: su descripción */
    if (id == TXT_NONE && it->type == T_VERSION) return tr_version_desc(pending);
    /* DEPURACIÓN: la tecla y el botón del mando que tenga asignado */
    static const int pd[] = { PD_LIVES_, PD_TIME_, PD_GOD_, PD_WEAPON_, -1, PD_DIAMOND_, -1, -1, -1, -1 };
    if (it->type == T_DBG && it->page == DBG_SLOT && menu_slot_text) return menu_slot_text(1);
    if (it->type == T_PLAY && rec_mode != REC_PLAYING) {
        static char s[96];
        int n = menu_rec_count ? menu_rec_count() : 0;
        if (!n) return tr(TXT_MSG_REC_NONE);
        snprintf(s, sizeof s, tr(TXT_H_PLAY_SEL), menu_rec_info(rec_sel < n ? rec_sel : 0));
        return s;
    }
    if (it->type == T_DBG && pd[it->page] >= 0 && menu_paddbg_text) {
        static char s[96];
        snprintf(s, sizeof s, tr(id), menu_paddbg_text(pd[it->page]));
        return s;
    }
    return tr(id);
}

void menu_draw(uint32_t *fb) {
    if (!menu_visible) return;
    fix_sel();
    /* Oscurecer el juego */
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++)
        fb[i] = (fb[i] >> 3) & 0x1F1F1F;

    const page_t *pg = &pages[page];
    if (page == PAGE_ACH) { ach_page_draw(fb); return; }
    if (page == PAGE_SCORES) { draw_scores(fb); return; }   /* su título es la versión */
    center(fb, 1, tr(pg->title), page ? C_HEADER : C_TITLE);
    /* Una línea de por medio entre opciones; el menú principal, centrado */
    /* (las opciones que no existen en esta placa no ocupan línea) */
    int shown = 0;
    for (int i = 0; i < pg->n; i++) shown += available(&pg->items[i]);
    int row = page ? 4 : (26 - shown * 2) / 2 + 1;
    char buf[64];
    int adv = 0;
    for (int i = 0; i < pg->n; i++, row += adv) {
        const item_t *it = &pg->items[i];
        int on = i == SEL;
        adv = available(it) ? 2 : 0;
        if (it->type == T_BLANK || it->type == T_LINK || !available(it)) continue;
        if (it->type == T_HEADER) { center(fb, row, tr(it->label), C_TITLE); continue; }
        if (on) row_fill(fb, row, C_BAR);
        int lab = it->label;
        if (it->type == T_DBG && version_cur()->hw == HW_DIAMRUN) {     /* Diamond Run */
            if (it->page == DBG_TIME) lab = TXT_DBG_ENERGY;
            if (it->page == DBG_LEVEL) lab = TXT_DBG_SCENE;
        }
        if (it->type == T_PADDBG && it->page == PD_TIME_ && version_cur()->hw == HW_DIAMRUN) lab = TXT_DBG_ENERGY;
        const char *label = it->type == T_SUB && it->page == PAGE_ACH ? ach_menu_label() : tr(lab);
        if (page == 0 && it->type == T_VERSION) {
            char s[64];
            snprintf(s, sizeof s, on ? "< %s >" : "%s", value_text(it, buf, sizeof buf));
            int lw = video_text_len(label) + 1;
            int x = (32 - lw - video_text_len(s)) / 2;
            video_text(fb, x, row, label, C_LABEL);
            video_text(fb, x + lw, row, s,
                       it->type == T_VERSION && pending != version_index() ? C_TITLE : C_VALUE);
        } else if (page == 0) {
            char s[64];
            snprintf(s, sizeof s, it->type == T_SUB ? "%s  >" : "%s", label);
            center(fb, row, s, it->type == T_SUB ? (on ? C_VALUE : C_HEADER) : (on ? C_VALUE : C_LABEL));
        } else if (it->type == T_SUB) {          /* submenú dentro de SISTEMA */
            char s[64];
            snprintf(s, sizeof s, "%s  >", label);
            video_text(fb, 2, row, s, on ? C_VALUE : C_HEADER);
        } else if (it->type == T_CTRL || it->type == T_CTRL_DEFAULT) {
            /* la asignación ocupa más: desde la columna 12 */
            video_text(fb, 2, row, label, C_LABEL);
            if (it->type == T_CTRL) {
                char v[24];
                snprintf(v, sizeof v, "%.20s", on && capturing ? "?" : value_text(it, buf, sizeof buf));
                video_text(fb, 12, row, v, on ? (capturing ? C_TITLE : C_VALUE) : C_DIM);
            }
        } else {
            video_text(fb, 2, row, label, C_LABEL);
            const char *v = on && capturing ? "?" : value_text(it, buf, sizeof buf);
            /* en DEPURACIÓN los valores son cortos (SÍ/NO, arma, número): más
               sitio para las etiquetas, que así no hay que abreviar */
            int vx = page == PAGE_DEBUG || page == PAGE_PADDBG ? 22 : 16;
            video_text(fb, vx, row, v, on ? C_VALUE : C_DIM);
            if (on && it->type != T_EXPORT && !(it->type == T_DBG && (it->page == DBG_SAVE || it->page == DBG_LOAD))) {   /* GUARDAR, CARGAR y EXPORTAR: solo Intro, sin flechas */
                video_text(fb, vx - 1, row, "<", C_TITLE);
                video_text(fb, vx + video_text_len(v), row, ">", C_TITLE);
            }
        }
    }
    if (page == PAGE_ABOUT) draw_about(fb);
    center(fb, 25, help_text(CUR), C_HEADER);
    center(fb, 27, tr(IS_GAME_PAGE(page) ? TXT_FOOT_GAME : page == PAGE_ABOUT ? TXT_FOOT_BACK : page ? TXT_FOOT_SUB : TXT_FOOT_MAIN), C_DIM);
}
