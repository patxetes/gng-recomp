/*
 * input.c - Teclado y mandos de los dos jugadores, configurables.
 *
 * En la configuración cada acción es una línea como
 *     control1_disparar = tecla:Left Ctrl; tecla:Z; mando:x; mando:b
 * con los nombres de tecla y botón de SDL.
 */
#include <stdio.h>
#include <string.h>
#include <ctype.h>

#include "input.h"
#include "config.h"
#include "cpu.h"
#include "runtime.h"
#include "version.h"
#include "gamevars.h"
#include "lang.h"

binding_t binds[2][NUM_ACTIONS];

static SDL_GameController *pads[2];
static SDL_JoystickID pad_id[2] = { -1, -1 };

#define STICK_DEADZONE 12000

static int has_key(const binding_t *b, int sc) { return sc && (b->keys[0] == sc || b->keys[1] == sc); }
static int has_button(const binding_t *b, int bt) { return bt >= 0 && (b->buttons[0] == bt || b->buttons[1] == bt); }

/* Una tecla solo puede hacer una cosa: en la recreativa de pie los dos
   jugadores van al mismo puerto, así que una tecla repetida (en dos acciones
   o en los dos jugadores) se mezcla, p. ej. izquierda+derecha = quieto.
   Quitar la tecla sc de todas las acciones salvo (keep_p, keep_a). */
static void drop_key(int sc, int keep_p, int keep_a) {
    for (int p = 0; p < 2; p++)
        for (int a = 0; a < NUM_ACTIONS; a++) {
            if (p == keep_p && a == keep_a) continue;
            binding_t *b = &binds[p][a];
            if (b->keys[1] == sc) b->keys[1] = 0;
            if (b->keys[0] == sc) { b->keys[0] = b->keys[1]; b->keys[1] = 0; }
        }
}

/* Lo mismo con un botón, dentro del mando de un jugador */
static void drop_button(int p, int bt, int keep_a) {
    for (int a = 0; a < NUM_ACTIONS; a++) {
        if (a == keep_a) continue;
        binding_t *b = &binds[p][a];
        if (b->buttons[1] == bt) b->buttons[1] = -1;
        if (b->buttons[0] == bt) { b->buttons[0] = b->buttons[1]; b->buttons[1] = -1; }
    }
}

/* Deja cada tecla en un solo sitio: la primera vez que sale (jugador 1
   antes que 2, en el orden de las acciones) */
static int dedupe(void) {
    int fixed = 0;
    for (int p = 0; p < 2; p++)
        for (int a = 0; a < NUM_ACTIONS; a++) {
            binding_t *b = &binds[p][a];
            if (b->keys[0] && b->keys[0] == b->keys[1]) { b->keys[1] = 0; fixed++; }
            for (int i = 0; i < 2; i++) {
                int sc = b->keys[i];
                if (!sc) continue;
                for (int q = p; q < 2; q++)
                    for (int c = (q == p ? a + 1 : 0); c < NUM_ACTIONS; c++)
                        if (has_key(&binds[q][c], sc)) { fixed++; drop_key(sc, p, a); }
            }
            for (int i = 0; i < 2; i++) {
                int bt = b->buttons[i];
                if (bt < 0) continue;
                for (int c = a + 1; c < NUM_ACTIONS; c++)
                    if (has_button(&binds[p][c], bt)) { fixed++; drop_button(p, bt, a); }
            }
        }
    return fixed;
}

/* ---- valores por defecto ---- */

static void set(binding_t *b, int k1, int k2, int b1, int b2) {
    b->keys[0] = k1; b->keys[1] = k2;
    b->buttons[0] = b1; b->buttons[1] = b2;
}

void input_defaults(int p) {
    binding_t *b = binds[p];
    if (p == 0) {
        set(&b[ACT_UP],    SDL_SCANCODE_UP, 0, SDL_CONTROLLER_BUTTON_DPAD_UP, -1);
        set(&b[ACT_DOWN],  SDL_SCANCODE_DOWN, 0, SDL_CONTROLLER_BUTTON_DPAD_DOWN, -1);
        set(&b[ACT_LEFT],  SDL_SCANCODE_LEFT, 0, SDL_CONTROLLER_BUTTON_DPAD_LEFT, -1);
        set(&b[ACT_RIGHT], SDL_SCANCODE_RIGHT, 0, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, -1);
        set(&b[ACT_FIRE],  SDL_SCANCODE_LCTRL, SDL_SCANCODE_Z, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_B);
        set(&b[ACT_JUMP],  SDL_SCANCODE_LALT, SDL_SCANCODE_X, SDL_CONTROLLER_BUTTON_A, -1);
        set(&b[ACT_START], SDL_SCANCODE_1, 0, SDL_CONTROLLER_BUTTON_START, -1);
        set(&b[ACT_COIN],  SDL_SCANCODE_5, 0, SDL_CONTROLLER_BUTTON_BACK, -1);
    } else {
        /* las de MAME para el jugador 2 */
        /* U H J K: lejos de las teclas del modo depuración (L, T, G, W) */
        set(&b[ACT_UP],    SDL_SCANCODE_U, 0, SDL_CONTROLLER_BUTTON_DPAD_UP, -1);
        set(&b[ACT_DOWN],  SDL_SCANCODE_J, 0, SDL_CONTROLLER_BUTTON_DPAD_DOWN, -1);
        set(&b[ACT_LEFT],  SDL_SCANCODE_H, 0, SDL_CONTROLLER_BUTTON_DPAD_LEFT, -1);
        set(&b[ACT_RIGHT], SDL_SCANCODE_K, 0, SDL_CONTROLLER_BUTTON_DPAD_RIGHT, -1);
        set(&b[ACT_FIRE],  SDL_SCANCODE_A, 0, SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_B);
        set(&b[ACT_JUMP],  SDL_SCANCODE_S, 0, SDL_CONTROLLER_BUTTON_A, -1);
        set(&b[ACT_START], SDL_SCANCODE_2, 0, SDL_CONTROLLER_BUTTON_START, -1);
        set(&b[ACT_COIN],  SDL_SCANCODE_6, 0, SDL_CONTROLLER_BUTTON_BACK, -1);
    }
}

void input_reset_player(int p) {
    input_defaults(p);
    /* si el otro jugador usaba alguna de estas teclas, se la queda este */
    for (int a = 0; a < NUM_ACTIONS; a++)
        for (int i = 0; i < 2; i++)
            if (binds[p][a].keys[i]) drop_key(binds[p][a].keys[i], p, a);
}

/* ---- guardar / leer ---- */

void input_save(void) {
    for (int p = 0; p < 2; p++)
        for (int a = 0; a < NUM_ACTIONS; a++) {
            char *s = cfg.controls[p][a];
            size_t n = sizeof cfg.controls[p][a], used = 0;
            s[0] = 0;
            for (int i = 0; i < 2; i++)
                if (binds[p][a].keys[i])
                    used += (size_t)snprintf(s + used, used < n ? n - used : 0, "%stecla:%s",
                                             used ? "; " : "", SDL_GetScancodeName(binds[p][a].keys[i]));
            for (int i = 0; i < 2; i++)
                if (binds[p][a].buttons[i] >= 0)
                    used += (size_t)snprintf(s + used, used < n ? n - used : 0, "%smando:%s",
                                             used ? "; " : "",
                                             SDL_GameControllerGetStringForButton(binds[p][a].buttons[i]));
            if (!used) snprintf(s, n, "-");
        }
}

void input_load(void) {
    for (int p = 0; p < 2; p++) {
        input_defaults(p);
        for (int a = 0; a < NUM_ACTIONS; a++) {
            const char *s = cfg.controls[p][a];
            if (!s[0]) continue;                    /* no estaba en el fichero: por defecto */
            binding_t b = { { 0, 0 }, { -1, -1 } };
            int nk = 0, nb = 0;
            char tmp[sizeof cfg.controls[p][a]];
            snprintf(tmp, sizeof tmp, "%s", s);
            for (char *tok = strtok(tmp, ";"); tok; tok = strtok(NULL, ";")) {
                while (*tok == ' ') tok++;
                char *e = tok + strlen(tok);
                while (e > tok && e[-1] == ' ') *--e = 0;
                if (!strncmp(tok, "tecla:", 6) && nk < 2) {
                    SDL_Scancode sc = SDL_GetScancodeFromName(tok + 6);
                    if (sc != SDL_SCANCODE_UNKNOWN) b.keys[nk++] = sc;
                } else if (!strncmp(tok, "mando:", 6) && nb < 2) {
                    SDL_GameControllerButton bt = SDL_GameControllerGetButtonFromString(tok + 6);
                    if ((int)bt != SDL_CONTROLLER_BUTTON_INVALID) b.buttons[nb++] = (int)bt;
                }
            }
            binds[p][a] = b;
        }
    }
    /* Las teclas de serie del jugador 2 eran R F D G hasta la 2026.12.05-2, y la
       G es la del modo dios: si siguen esas cuatro, se pasan a las nuevas */
    {
        static const int old[4] = { SDL_SCANCODE_R, SDL_SCANCODE_F, SDL_SCANCODE_D, SDL_SCANCODE_G };
        static const int now[4] = { SDL_SCANCODE_U, SDL_SCANCODE_J, SDL_SCANCODE_H, SDL_SCANCODE_K };
        int same = 1;
        for (int a = 0; a < 4; a++)
            if (binds[1][a].keys[0] != old[a] || binds[1][a].keys[1]) same = 0;
        if (same) for (int a = 0; a < 4; a++) binds[1][a].keys[0] = now[a];
    }
    int fixed = dedupe();
    if (fixed) fprintf(stderr, "controls: there were repeated keys or buttons; each stays where it appears first (%d)\n", fixed);
}

/* ---- mandos: el primero que se conecta es el del jugador 1 ---- */

static void open_into(int slot, int index) {
    pads[slot] = SDL_GameControllerOpen(index);
    if (!pads[slot]) return;
    pad_id[slot] = SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(pads[slot]));
    printf(tr(TXT_C_PAD), SDL_GameControllerName(pads[slot]));
    printf(" (%d)\n", slot + 1);
}

void input_open_pads(void) {
    for (int i = 0; i < SDL_NumJoysticks(); i++) {
        if (!SDL_IsGameController(i)) continue;
        SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(i);
        if (id == pad_id[0] || id == pad_id[1]) continue;
        for (int s = 0; s < 2; s++)
            if (!pads[s]) { open_into(s, i); break; }
    }
}

void input_close_pads(void) {
    for (int s = 0; s < 2; s++)
        if (pads[s]) { SDL_GameControllerClose(pads[s]); pads[s] = NULL; pad_id[s] = -1; }
}

int input_device_event(const SDL_Event *e) {
    if (e->type == SDL_CONTROLLERDEVICEADDED) { input_open_pads(); return 1; }
    if (e->type == SDL_CONTROLLERDEVICEREMOVED) {
        for (int s = 0; s < 2; s++)
            if (pads[s] && pad_id[s] == e->cdevice.which) {
                SDL_GameControllerClose(pads[s]);
                pads[s] = NULL;
                pad_id[s] = -1;
            }
        input_open_pads();
        return 1;
    }
    return 0;
}

const char *input_pad_name(int p) { return pads[p] ? SDL_GameControllerName(pads[p]) : NULL; }

static int pad_slot(SDL_JoystickID id) {
    for (int s = 0; s < 2; s++) if (pads[s] && pad_id[s] == id) return s;
    return -1;
}

int input_pad_player(SDL_JoystickID id) { int p = pad_slot(id); return p < 0 ? 0 : p; }

/* ---- moneda y empezar: pulsos ---- */

typedef struct { int queued, phase; } pulse_t;
static pulse_t coin_pulse[2], start_pulse[2];

/* INICIO RÁPIDO: si no hay créditos, se mete la moneda y, cuando la placa
   la cuenta, se pulsa EMPEZAR (solo Ghosts'n Goblins) */
static int direct_req[2];       /* frames que quedan esperando los créditos */

static unsigned credits(void) { return (unsigned)(board.ram[RAM_CREDITS] << 8 | board.ram[RAM_CREDITS + 1]); }

static void start_request(int p) {
    if (cfg.direct_start && version_is_gng() && board.ram[RAM_MODE] != MODE_GAME &&
        credits() < (unsigned)(p + 1)) {
        direct_req[p] = 181;           /* la primera moneda, al momento */
        return;
    }
    start_pulse[p].queued++;
}

void input_direct_start(int p) {        /* A del mando en la demo */
    if (cfg.direct_start && version_is_gng() && board.ram[RAM_MODE] != MODE_GAME && !direct_req[p])
        start_request(p);
}

static void direct_step(void) {
    for (int p = 0; p < 2; p++) {
        if (!direct_req[p]) continue;
        direct_req[p]--;
        if (credits() >= (unsigned)(p + 1)) {
            if (!start_pulse[p].queued && !coin_pulse[p].phase) { start_pulse[p].queued++; direct_req[p] = 0; }
        } else if (!coin_pulse[p].queued && !coin_pulse[p].phase && direct_req[p] % 30 == 0) {
            coin_pulse[p].queued++;     /* una moneda cada medio segundo hasta que cuente */
        }
    }
}

static int pulse_step(pulse_t *p, int on_frames) {
    if (p->phase == 0 && p->queued) { p->queued--; p->phase = on_frames + 3; }
    if (p->phase == 0) return 0;
    p->phase--;
    return p->phase >= 3;      /* primeros on_frames: pulsado; últimos 3: suelto */
}


/* Mando: la moneda y el empezar cuentan al SOLTAR el botón, y solo si
   mientras tanto no se ha pulsado el otro: así Select+Start (abrir el menú)
   no mete una moneda ni empieza partida. */
static int pad_held[2][2];      /* [mando][0 moneda, 1 empezar] */
static int pad_combo[2];        /* se ha hecho la combinación: no cuenta nada al soltar */

int input_pad_event(const SDL_Event *e) {
    if (e->type != SDL_CONTROLLERBUTTONDOWN && e->type != SDL_CONTROLLERBUTTONUP) return 0;
    int p = pad_slot(e->cbutton.which);
    if (p < 0) return 0;
    int k = has_button(&binds[p][ACT_COIN], e->cbutton.button) ? 0 :
            has_button(&binds[p][ACT_START], e->cbutton.button) ? 1 : -1;
    if (k < 0) return 0;
    if (e->type == SDL_CONTROLLERBUTTONDOWN) {
        pad_held[p][k] = 1;
        if (pad_held[p][k ^ 1]) { pad_combo[p] = 1; return 2; }
        return 1;
    }
    if (!pad_held[p][k]) return 1;      /* la pulsación fue para el menú */
    pad_held[p][k] = 0;
    if (!pad_combo[p]) {
        if (k == 0) coin_pulse[p].queued++;
        else start_request(p);
    }
    if (!pad_held[p][0] && !pad_held[p][1]) pad_combo[p] = 0;
    return 1;
}

void input_pad_forget(void) { memset(pad_held, 0, sizeof pad_held); memset(pad_combo, 0, sizeof pad_combo); }

int input_button_bound(int bt) {
    for (int p = 0; p < 2; p++)
        for (int a = 0; a < NUM_ACTIONS; a++)
            if (has_button(&binds[p][a], bt)) return 1;
    return 0;
}

int input_press_event(const SDL_Event *e) {
    int hit = 0;
    for (int p = 0; p < 2; p++) {
        int coin = 0, start = 0;
        if (e->type == SDL_KEYDOWN && !e->key.repeat) {
            coin = has_key(&binds[p][ACT_COIN], e->key.keysym.scancode);
            start = has_key(&binds[p][ACT_START], e->key.keysym.scancode);
        }
        if (coin) coin_pulse[p].queued++;
        if (start) start_request(p);
        hit |= coin | start;
    }
    return hit;
}

/* ---- lectura de cada frame ---- */

static int pressed(int p, int a, const Uint8 *k) {
    const binding_t *b = &binds[p][a];
    for (int i = 0; i < 2; i++) if (b->keys[i] && k[b->keys[i]]) return 1;
    if (pads[p])
        for (int i = 0; i < 2; i++)
            if (b->buttons[i] >= 0 && SDL_GameControllerGetButton(pads[p], b->buttons[i])) return 1;
    return 0;
}

static uint8_t player_bits(int p, const Uint8 *k) {
    uint8_t v = 0;
    if (pressed(p, ACT_RIGHT, k)) v |= IN_RIGHT;
    if (pressed(p, ACT_LEFT, k)) v |= IN_LEFT;
    if (pressed(p, ACT_DOWN, k)) v |= IN_DOWN;
    if (pressed(p, ACT_UP, k)) v |= IN_UP;
    if (pressed(p, ACT_FIRE, k)) v |= IN_FIRE;
    if (pressed(p, ACT_JUMP, k)) v |= IN_JUMP;
    if (pads[p]) {
        Sint16 ax = SDL_GameControllerGetAxis(pads[p], SDL_CONTROLLER_AXIS_LEFTX);
        Sint16 ay = SDL_GameControllerGetAxis(pads[p], SDL_CONTROLLER_AXIS_LEFTY);
        if (ax > STICK_DEADZONE) v |= IN_RIGHT;
        if (ax < -STICK_DEADZONE) v |= IN_LEFT;
        if (ay > STICK_DEADZONE) v |= IN_DOWN;
        if (ay < -STICK_DEADZONE) v |= IN_UP;
    }
    /* Izquierda+derecha o arriba+abajo a la vez no existen en un joystick real */
    if ((v & (IN_LEFT | IN_RIGHT)) == (IN_LEFT | IN_RIGHT)) v &= (uint8_t)~(IN_LEFT | IN_RIGHT);
    if ((v & (IN_UP | IN_DOWN)) == (IN_UP | IN_DOWN)) v &= (uint8_t)~(IN_UP | IN_DOWN);
    return v;
}

/* Al volver del menú, lo que siga pulsado (B para cerrar, A en GUARDAR...)
   no llega al juego hasta soltarlo: si no, el caballero dispara o salta */
static uint8_t held_block[2];

void input_block_held(void) {
    const Uint8 *k = SDL_GetKeyboardState(NULL);
    held_block[0] = player_bits(0, k);
    held_block[1] = player_bits(1, k);
}

void input_read(void) {
    const Uint8 *k = SDL_GetKeyboardState(NULL);
    uint8_t p1 = player_bits(0, k), p2 = player_bits(1, k), sys = 0;
    direct_step();
    held_block[0] &= p1;                /* lo soltado deja de estar bloqueado */
    held_block[1] &= p2;
    p1 &= (uint8_t)~held_block[0];
    p2 &= (uint8_t)~held_block[1];
    if (pulse_step(&start_pulse[0], 3)) sys |= SYS_START1;
    if (pulse_step(&start_pulse[1], 3)) sys |= SYS_START2;
    if (pulse_step(&coin_pulse[0], 4)) sys |= SYS_COIN1;
    if (pulse_step(&coin_pulse[1], 4)) sys |= SYS_COIN2;
    if (k[SDL_SCANCODE_9]) sys |= SYS_SERVICE;

    int cocktail = version_is_gng() && (cfg.dsw2 & 0x04);   /* DIP «MUEBLE: MESA» */
    if (!cocktail) {
        /* Mueble vertical: los dos se turnan con el puerto del jugador 1 */
        uint8_t m = p1 | p2;
        if ((m & (IN_LEFT | IN_RIGHT)) == (IN_LEFT | IN_RIGHT)) m &= (uint8_t)~(IN_LEFT | IN_RIGHT);
        if ((m & (IN_UP | IN_DOWN)) == (IN_UP | IN_DOWN)) m &= (uint8_t)~(IN_UP | IN_DOWN);
        p1 = m;
        p2 = 0;
    }
    board.in_p1 = (uint8_t)~p1;
    board.in_p2 = (uint8_t)~p2;
    board.in_system = (uint8_t)~sys;
}

/* ---- teclas ---- */

int input_reserved(SDL_Scancode sc) {
    return sc == SDL_SCANCODE_ESCAPE || sc == SDL_SCANCODE_TAB || sc == SDL_SCANCODE_P ||
           sc == SDL_SCANCODE_M || sc == SDL_SCANCODE_9 ||
           (sc >= SDL_SCANCODE_F1 && sc <= SDL_SCANCODE_F12);
}

int input_key_bound(SDL_Scancode sc) {
    for (int p = 0; p < 2; p++)
        for (int a = 0; a < NUM_ACTIONS; a++)
            if (has_key(&binds[p][a], sc)) return 1;
    return 0;
}

/* ---- texto para el menú ---- */

static void short_key(SDL_Scancode sc, char *out, size_t n) {
    const char *name = SDL_GetScancodeName(sc);
    char tmp[40];
    if (!strncmp(name, "Left ", 5)) snprintf(tmp, sizeof tmp, "L%s", name + 5);
    else if (!strncmp(name, "Right ", 6) && name[6]) snprintf(tmp, sizeof tmp, "R%s", name + 6);
    else if (!strncmp(name, "Keypad ", 7)) snprintf(tmp, sizeof tmp, "KP%s", name + 7);
    else snprintf(tmp, sizeof tmp, "%s", name);
    size_t j = 0;
    for (size_t i = 0; tmp[i] && j + 1 < n; i++)
        if (tmp[i] != ' ') out[j++] = (char)toupper((unsigned char)tmp[i]);
    out[j] = 0;
}

static const char *short_button(int bt) {
    switch (bt) {
    case SDL_CONTROLLER_BUTTON_A: return "A";
    case SDL_CONTROLLER_BUTTON_B: return "B";
    case SDL_CONTROLLER_BUTTON_X: return "X";
    case SDL_CONTROLLER_BUTTON_Y: return "Y";
    case SDL_CONTROLLER_BUTTON_BACK: return "BACK";
    case SDL_CONTROLLER_BUTTON_GUIDE: return "GUIDE";
    case SDL_CONTROLLER_BUTTON_START: return "START";
    case SDL_CONTROLLER_BUTTON_LEFTSTICK: return "L3";
    case SDL_CONTROLLER_BUTTON_RIGHTSTICK: return "R3";
    case SDL_CONTROLLER_BUTTON_LEFTSHOULDER: return "LB";
    case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER: return "RB";
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return "CURSOR\xE2\x86\x91";
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return "CURSOR\xE2\x86\x93";
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return "CURSOR\xE2\x86\x90";
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return "CURSOR\xE2\x86\x92";
    default: return "?";
    }
}

const char *input_binding_text(int p, int a, char *buf, size_t n) {
    const binding_t *b = &binds[p][a];
    size_t used = 0;
    buf[0] = 0;
    for (int i = 0; i < 2; i++)
        if (b->keys[i]) {
            char k[24];
            short_key(b->keys[i], k, sizeof k);
            used += (size_t)snprintf(buf + used, used < n ? n - used : 0, "%s%s", used ? " " : "", k);
        }
    if (!used && (b->buttons[0] >= 0 || b->buttons[1] >= 0))
        used = (size_t)snprintf(buf, n, "-");          /* sin tecla, con botón */
    int first = 1;
    for (int i = 0; i < 2; i++)
        if (b->buttons[i] >= 0) {
            used += (size_t)snprintf(buf + used, used < n ? n - used : 0, "%s%s",
                                     first ? (used ? " / " : "/ ") : " ", short_button(b->buttons[i]));
            first = 0;
        }
    if (!buf[0]) snprintf(buf, n, "-");
    return buf;
}

/* ---- captura ---- */

int input_capture(int p, int a, const SDL_Event *e) {
    binding_t *b = &binds[p][a];
    if (e->type == SDL_KEYDOWN && !e->key.repeat) {
        SDL_Scancode sc = e->key.keysym.scancode;
        if (sc == SDL_SCANCODE_ESCAPE) return 1;                    /* cancelar */
        if (sc == SDL_SCANCODE_DELETE || sc == SDL_SCANCODE_BACKSPACE) {
            b->keys[0] = b->keys[1] = 0;
            b->buttons[0] = b->buttons[1] = -1;
            return 1;
        }
        if (input_reserved(sc)) return 0;                           /* no vale: seguir esperando */
        drop_key(sc, p, a);                                         /* se quita de donde estuviera */
        b->keys[0] = sc;                                            /* y sustituye a las de esta acción */
        b->keys[1] = 0;
        return 1;
    }
    if (e->type == SDL_CONTROLLERBUTTONDOWN) {
        int bt = e->cbutton.button;
        if (bt == SDL_CONTROLLER_BUTTON_GUIDE || bt == SDL_CONTROLLER_BUTTON_MISC1) return 0;   /* abre el menú */
        drop_button(p, bt, a);
        b->buttons[0] = bt;
        b->buttons[1] = -1;
        return 1;
    }
    return 0;
}

/* ---- botones del mando para la depuración ---- */

int paddbg[NUM_PADDBG];

static const int paddbg_default[NUM_PADDBG] = {
    -1, SDL_CONTROLLER_BUTTON_LEFTSHOULDER, SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, PADDBG_LT,
    PADDBG_RT, PADDBG_RT, -1, -1 };     /* arma (GnG) y diamante (Diamond Run) comparten RT */

void input_paddbg_defaults(void) { memcpy(paddbg, paddbg_default, sizeof paddbg); }

static const char *paddbg_name(int code) {
    if (code == PADDBG_LT) return "lefttrigger";
    if (code == PADDBG_RT) return "righttrigger";
    if (code < 0) return "-";
    const char *s = SDL_GameControllerGetStringForButton((SDL_GameControllerButton)code);
    return s ? s : "-";
}

void input_paddbg_load(void) {
    input_paddbg_defaults();
    for (int a = 0; a < NUM_PADDBG; a++) {
        const char *s = cfg.paddbg[a];
        if (!s[0]) continue;
        if (!strcmp(s, "-")) paddbg[a] = -1;
        else if (!strcmp(s, "lefttrigger")) paddbg[a] = PADDBG_LT;
        else if (!strcmp(s, "righttrigger")) paddbg[a] = PADDBG_RT;
        else {
            int bt = SDL_GameControllerGetButtonFromString(s);
            if (bt != SDL_CONTROLLER_BUTTON_INVALID) paddbg[a] = bt;
        }
    }
}

void input_paddbg_save(void) {
    for (int a = 0; a < NUM_PADDBG; a++)
        snprintf(cfg.paddbg[a], sizeof cfg.paddbg[a], "%s", paddbg[a] == paddbg_default[a] ? "" : paddbg_name(paddbg[a]));
}

/* Las de un juego no estorban a las del otro (arma solo en GnG, diamante
   solo en Diamond Run) */
static int paddbg_same_game(int a, int b) {
    return !((a == PD_WEAPON && b == PD_DIAMOND) || (a == PD_DIAMOND && b == PD_WEAPON));
}

int input_paddbg_find(int code) {
    if (code < 0) return -1;
    for (int a = 0; a < NUM_PADDBG; a++) {
        if (paddbg[a] != code) continue;
        if (a == PD_WEAPON && !version_is_gng()) continue;
        if (a == PD_DIAMOND && version_cur()->hw != HW_DIAMRUN) continue;
        return a;
    }
    return -1;
}

const char *input_paddbg_text(int a) {
    int c = paddbg[a];
    if (c == PADDBG_LT) return "LT";
    if (c == PADDBG_RT) return "RT";
    if (c < 0) return tr(TXT_NONE_BUTTON);
    const char *s = short_button(c);
    if (strcmp(s, "?")) return s;
    static char buf[24];                /* otros (palas traseras...): el nombre de SDL */
    snprintf(buf, sizeof buf, "%s", paddbg_name(c));
    for (char *q = buf; *q; q++) *q = (char)toupper((unsigned char)*q);
    return buf;
}

/* Captura: botón o gatillo nuevo; el mismo que ya tenía = ninguno.
   Los botones del juego (disparar, saltar...) no valen: cancelan. Teclado: Supr o
   Retroceso = ninguno, Esc = dejarlo como estaba. */
int input_paddbg_capture(int a, const SDL_Event *e) {
    int code = -2;
    if (e->type == SDL_KEYDOWN && !e->key.repeat) {
        SDL_Scancode sc = e->key.keysym.scancode;
        if (sc == SDL_SCANCODE_ESCAPE) return 1;
        if (sc == SDL_SCANCODE_DELETE || sc == SDL_SCANCODE_BACKSPACE) { paddbg[a] = -1; return 1; }
        return 0;
    }
    if (e->type == SDL_CONTROLLERBUTTONDOWN) {
        int bt = e->cbutton.button;
        if (bt == SDL_CONTROLLER_BUTTON_GUIDE || bt == SDL_CONTROLLER_BUTTON_MISC1) return 0;
        if (input_button_bound(bt) && paddbg[a] != bt) return 1;   /* uno del juego: cancelar */
        code = bt;
    } else if (e->type == SDL_CONTROLLERAXISMOTION && e->caxis.value > 16000) {
        if (e->caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT) code = PADDBG_LT;
        else if (e->caxis.axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT) code = PADDBG_RT;
    }
    if (code == -2) return 0;
    if (paddbg[a] == code) { paddbg[a] = -1; return 1; }
    for (int b = 0; b < NUM_PADDBG; b++)                /* cada botón, una sola acción */
        if (b != a && paddbg[b] == code && paddbg_same_game(a, b)) paddbg[b] = -1;
    paddbg[a] = code;
    return 1;
}
