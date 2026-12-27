/*
 * debug.c - Modo de depuración: panel con las variables del juego, trucos,
 * selector de nivel y guardar/cargar estado.
 *
 * Todo funciona leyendo y escribiendo la RAM del juego desde fuera, entre
 * frame y frame: el código original no se toca.
 */
#include <stdio.h>
#include <string.h>

#include "cpu.h"
#include "debug.h"
#include "cyr_font.h"
#include "runtime.h"
#include "sound.h"
#include "video.h"
#include "version.h"
#include "lang.h"

debug_t dbg = { .weapon_req = -1, .force_weapon = -1 };

/* Nombres de las armas por su número en $73 (comprobados disparando cada una) */
static const int weapon_names[NUM_WEAPONS] = { TXT_W_TORCH, TXT_W_LANCE, TXT_W_AXE, TXT_W_SHIELD, TXT_W_DAGGER };

const char *debug_weapon_name(int w) {
    if (w == 3 && version_cur()->cross) return tr(TXT_W_CROSS);   /* versiones japonesas */
    return (w >= 0 && w < NUM_WEAPONS) ? tr(weapon_names[w]) : "?";
}

/* Ganchos del código recompilado (HOOKS en tools/recomp.py; sus direcciones,
   por versión, en tools/versions.py). Modo dios: las rutinas que comprueban si un enemigo (f0fb) o un proyectil
   enemigo (f530) tocan a Arthur terminan nada más empezar, igual que hacen
   cuando Arthur es invulnerable tras un golpe, pero sin el parpadeo. */
/* 16:9: lo de 2026.12.27 (tope de cámara de cada nivel, bordes, pájaros). Las grabaciones de antes van
   sin ello (0) y las de los primeros días con 1: al reaparecer podía mover a Arthur o pisar el fondo; con 2, el suelo de los márgenes iba también
   en la casa de los Big Man; con 3, sin los dos retoques al mapa de video_map_fix */
int wide_edges = 4;
int wide_objects;       /* 16:9: objetos visibles también en los márgenes */


/* Cámara del 16:9 A (casos 8 y 9 de gng_hook) */
/* Todo lo que recuerdan los ganchos de un frame a otro va en mem: cambia la partida, así que
   va dentro de las grabaciones y de las fotos del reproductor (rec_state_* en replay.c) */
static struct {
    int cam_override;
    int16_t cam_target;
    uint16_t cam_last_ax;
    uint32_t cam_last_frame;
    uint16_t cam_floor, cam_floor_min;
    uint8_t cam_floor_level;
    int cam_floor_reset;
    uint8_t loop_was, player_was;
    uint8_t bird_waiting[40];                   /* gancho 3: pájaros del nivel 2 */
    uint16_t ex0[40], ey0[40];                  /* gancho 3 en B: dónde apareció cada enemigo y si se ha movido */
    uint8_t etype[40], emoved[40];
} mem = { .cam_last_frame = 0xffffffffu, .cam_floor_reset = 1 };
static uint8_t playing_was;                     /* el frame anterior ya se jugaba (lo último que se guarda: GNGMEM01 no lo tenía) */
size_t debug_hooks_size(void) { return sizeof mem + 1; }
void debug_hooks_save(uint8_t *p) { memcpy(p, &mem, sizeof mem); p[sizeof mem] = playing_was; }
void debug_hooks_load(const uint8_t *p, int old) { memcpy(&mem, p, sizeof mem); playing_was = old ? 0 : p[sizeof mem]; }
void debug_hooks_reset(void) {
    memset(&mem, 0, sizeof mem);
    mem.cam_last_frame = 0xffffffffu;
    playing_was = 0;
    mem.cam_floor_reset = 1;                    /* sin saber dónde empezó el tramo: el tope de ahora */
}
/* Tope de la cámara al empezar el tramo ($58 al empezar el nivel o al volver
   tras morir); la cámara del 16:9 nunca va más atrás. Se sigue cada frame. */

static void cam_floor_frame(uint8_t *ram) {
    uint16_t min = (uint16_t)(ram[0x58] << 8 | ram[0x59]);
    /* ($58 cambia después que el número de nivel: hasta que se juega se toma el que haya. Si no,
       quedaba el del nivel anterior y la cámara podía salirse 43 px por el principio de este) */
    int loading = wide_edges && (ram[RAM_PHASE] == 0 || (ram[RAM_PHASE] == 1 && ram[RAM_STEP] == 0));
    if (loading || mem.cam_floor_reset || ram[0x28] != 1 || ram[0x72] != mem.cam_floor_level || min < mem.cam_floor_min)
        mem.cam_floor = min;
    /* Al acabar la vuelta el juego no borra el punto de control: en la placa la última sala no
       puede activarlo (la cámara no se mueve). Aquí se pasaba un píxel al volver del margen y
       la vuelta siguiente empezaba en el bosque */
    /* (con dos jugadores la vuelta también cambia al pasar el turno) */
    if (!mem.cam_floor_reset && wide_objects && wide_edges && ram[RAM_LOOP] != mem.loop_was && ram[RAM_PLAYER] == mem.player_was &&
        mem.cam_floor_level == 6 && ram[RAM_LEVEL] == 0 && ram[RAM_PHASE] == 0)
        ram[RAM_CHECKPT] = 0;
    mem.loop_was = ram[RAM_LOOP];
    mem.player_was = ram[RAM_PLAYER];
    /* Una plataforma podía sacar a Arthur de la imagen (nivel 4): se queda en el borde, y ella sigue.
       (En el primer frame tras reaparecer Arthur ya está en su sitio y la cámara aún donde murió:
       ese no cuenta) */
    int playing = ram[0x28] == 1 && ram[RAM_PHASE] == 1 && ram[RAM_STEP] == 1, ready = playing_was || wide_edges < 2;
    playing_was = (uint8_t)playing;
    if (wide_objects && wide_edges && !dbg.free_cam && playing && ready && ram[RAM_ARTHUR + 3] != 3) {
        int cam = ram[0x9C] << 8 | ram[0x9D], at = (int16_t)((ram[RAM_ARTHUR + 6] << 8 | ram[RAM_ARTHUR + 7]) - cam);
        if (at < EDGE_LEFT && at > -200) {
            ram[RAM_ARTHUR + 6] = (uint8_t)((cam + EDGE_LEFT) >> 8);
            ram[RAM_ARTHUR + 7] = (uint8_t)(cam + EDGE_LEFT);
        }
    }
    mem.cam_floor_reset = 0;
    mem.cam_floor_min = min;
    mem.cam_floor_level = ram[0x72];
}

int gng_hook(int id) {
    if (id >= 4 && id <= 6) return dbg.god && version_cur()->hw == HW_DIAMRUN;   /* Diamond Run */
    if (!version_is_gng()) return 0;
    switch (id) {
    case 1:     /* colisión Arthur-enemigos */
    case 2:     /* colisión Arthur-proyectiles enemigos */
        return dbg.god;
    case 8:     /* tope izquierdo de la cámara (8430: cmpd <$58, D = X de la cámara) */
        /* 16:9 JUGABLES: la cámara puede volver 43 px (el margen) más allá del
           tope, para que se pueda llegar a lo que se ve en el margen izquierdo
           (una escalera, por ejemplo). Arthur sigue sin salir de la pantalla
           4:3; el fondo cuadra porque el juego dibuja la columna que entra por
           la izquierda y la franja 16:9 (342 px) cabe en los 512 px de fondo.
           Nunca más atrás de donde empezó el tramo (cam_floor): antes del
           principio de un nivel o del punto de control hay zonas que el juego
           no espera ver (otra paleta, la cámara que da la vuelta por debajo
           de 0 y deja a Arthur atascado...).
           En la placa la cámara se pega a Arthur (lo deja en x = 128) en cuanto
           puede; aquí eso sería un salto de hasta 80 px. Así que en esa franja
           extra la cámara solo acompaña lo que Arthur anda hacia la izquierda:
           se deja pasar la comparación y el caso 9 corrige el resultado.
           Con la CÁMARA LIBRE de la depuración no hay tope ninguno: por debajo
           de 0 la cámara da la vuelta y pasan cosas raras (es la gracia). */
        if (wide_objects || dbg.free_cam) {
            int cam = (int16_t)(c.a << 8 | c.b);
            int min = (int16_t)(board.ram[0x58] << 8 | board.ram[0x59]);
            uint16_t ax = (uint16_t)(board.ram[0x0506] << 8 | board.ram[0x0507]);
            int seguido = mem.cam_last_frame + 1 == board.frame;
            int paso = seguido ? (int16_t)(mem.cam_last_ax - ax) : 0;
            mem.cam_last_ax = ax;
            mem.cam_last_frame = board.frame;
            int lim = dbg.free_cam ? -0x7fff : min - WIDE_MARGIN;
            if (!dbg.free_cam && lim < (int)mem.cam_floor) lim = mem.cam_floor;
            if (cam <= min && cam > lim) {
                int nueva = cam - (paso > 0 ? paso : 0);
                if (nueva < lim) nueva = lim;
                mem.cam_target = (int16_t)nueva;
                mem.cam_override = 1;
                c.a = (uint8_t)((uint16_t)(min + 1) >> 8);   /* que la comparación pase */
                c.b = (uint8_t)(min + 1);
            }
        }
        return 0;
    case 9:     /* tras mover la cámara a la izquierda (844f, antes de mirar si entra columna) */
        if (mem.cam_override) {
            mem.cam_override = 0;
            board.ram[(uint16_t)(c.x - 10)] = (uint8_t)((uint16_t)mem.cam_target >> 8);
            board.ram[(uint16_t)(c.x - 9)] = (uint8_t)mem.cam_target;
            board.ram[(uint16_t)(c.x - 8)] = 0;
        }
        return 0;
    case 11:    /* ¿avanza la cámara? (81a3: cmpd #$0081 con D = X de Arthur - cámara, sin signo) */
        if (wide_objects && wide_edges && (c.a & 0x80)) c.a = c.b = 0;      /* está en el margen izquierdo, no a la derecha */
        return 0;
    case 10:    /* topes de Arthur (cmpd #$000A con D = lo que le falta hasta el borde de la pantalla 4:3) */
        /* En 16:9 se paraba a 53 px del borde de la imagen. Ahora llega a 20. El
           juego no sabe que hay suelo ahí: lo pone video_edge_fill */
        if (wide_objects && wide_edges) {
            int left = (int16_t)(c.a << 8 | c.b);
            /* (sin suelo puesto, como en la placa; y si ya está más allá, que no siga) */
            left += video_edge_ok;
            uint16_t d = (uint16_t)(left < 0 ? 0 : left);
            c.a = (uint8_t)(d >> 8);
            c.b = (uint8_t)d;
        }
        return 0;
    case 3:     /* ¿objeto visible? (8e41: cmpd 2,y con D = X + ancla - cámara) */
        if (wide_objects) {
            /* En 16:9 se le dice al juego que también es visible lo que está
               hasta WIDE_MARGIN píxeles más allá de cada borde, para que se
               vea llegar. Esa marca la usan también los choques y la lógica de
               varios enemigos, así que la partida puede ir algo distinta que
               en la placa (el manual lo avisa). Solo dibujarlos, sin que el
               juego los dé por visibles, se probó en 2026.12.08-5: el juego no
               anima ni mueve lo que está fuera de pantalla, y en los márgenes
               se veían figuras quietas y parpadeando. */
            /* Pájaros (enemigos de tipo 01 en la lista de $0880): mientras
               esperan a echar a volar están en un sitio provisional (siempre a
               la misma altura) y al despertar el juego los recoloca uno o dos
               frames después. En la placa ese sitio cae fuera de la pantalla;
               en el margen se vería un pájaro que salta de golpe a otra
               altura. Así que mientras esperan, y en la primera comprobación
               tras despertar (la visibilidad se recalcula cada 4 frames), se
               quedan sin margen, como en la placa. */
            /* Solo en el nivel 2: en el 1 los cuervos esperan posados en las
               lápidas, en su sitio de verdad, y se tienen que ver llegar. */
            uint16_t x = c.x;
            if (x >= 0x0890 && x < 0x0890 + 40 * 48 && (x - 0x0890) % 48 == 0) {
                int slot = (x - 0x0890) / 48;
                if (RD8((uint16_t)(x + 5)) == 0x01 && board.ram[0x72] == 1) {   /* pájaros del nivel 2, en JUGABLES y en el B de antes */
                    int waiting = RD8((uint16_t)(x - 13)) == 0x01 && RD8((uint16_t)(x - 12)) == 0x00;
                    int was = mem.bird_waiting[slot];
                    mem.bird_waiting[slot] = (uint8_t)waiting;
                    /* Pasada la casa de los Big Man los pájaros esperan ya en su sitio: se ven llegar */
                    int ex = RD8((uint16_t)(x - 10)) << 8 | RD8((uint16_t)(x - 9));
                    if ((waiting || was) && !(wide_edges && ex >= 6144)) return 0;
                }
            }
            if (wide_fix && x >= 0x0890 && x < 0x0890 + 40 * 48 && (x - 0x0890) % 48 == 0) {   /* quietos: solo en B */
                int slot = (x - 0x0890) / 48;
                /* Enemigos que esperan quietos fuera de la vista (los Big Man
                   del nivel 2 tienen sitios de espera fuera de la casa, en el
                   aire): mientras no se hayan movido desde que aparecieron, sin
                   margen, como en la placa, donde ese sitio nunca se ve. Un
                   salto grande de posición o de tipo es otro enemigo en el
                   mismo hueco (o el mismo, recolocado al despertar). */
                uint16_t ex = (uint16_t)(RD8((uint16_t)(x - 10)) << 8 | RD8((uint16_t)(x - 9)));
                uint16_t ey = (uint16_t)(RD8((uint16_t)(x - 7)) << 8 | RD8((uint16_t)(x - 6)));
                uint8_t et = RD8((uint16_t)(x + 5));
                int jx = (int16_t)(ex - mem.ex0[slot]), jy = (int16_t)(ey - mem.ey0[slot]);
                if (et != mem.etype[slot] || jx > 64 || jx < -64 || jy > 64 || jy < -64) {
                    mem.etype[slot] = et; mem.ex0[slot] = ex; mem.ey0[slot] = ey; mem.emoved[slot] = 0;
                } else if (ex != mem.ex0[slot] || ey != mem.ey0[slot]) mem.emoved[slot] = 1;
                if (!mem.emoved[slot]) return 0;
            }
            uint16_t d = (uint16_t)(c.a << 8 | c.b);
            uint16_t w = (uint16_t)(RD8(c.y + 2) << 8 | RD8((uint16_t)(c.y + 3)));
            if ((d > w && d <= w + WIDE_MARGIN) || ((int16_t)d >= -WIDE_MARGIN && (int16_t)d < 0)) {
                d = (int16_t)d < 0 ? 0 : w;
                c.a = (uint8_t)(d >> 8);
                c.b = (uint8_t)d;
            }
        }
        return 0;
    }
    return 0;
}

/* Mete una orden en la cola del juego, igual que su rutina 6909 */
void debug_push_command(uint16_t cmd) {
    unsigned y = (unsigned)(board.ram[RAM_CMD_WPTR] << 8 | board.ram[RAM_CMD_WPTR + 1]);
    if (y < 0x100 || y >= 0x140) return;          /* puntero raro: no tocar */
    board.ram[y] = (uint8_t)(cmd >> 8);
    board.ram[y + 1] = (uint8_t)cmd;
    y += 2;
    if (y >= 0x13F) y = 0x100;
    board.ram[RAM_CMD_WPTR] = (uint8_t)(y >> 8);
    board.ram[RAM_CMD_WPTR + 1] = (uint8_t)y;
}

static uint8_t prev_intro;
static unsigned prev_credits;
static unsigned prev_time = 0xFFFF;
static char msg[128];      /* UTF-8: hasta 2 bytes por letra */
static int msg_frames;

static unsigned ram16(int a) { return (unsigned)(board.ram[a] << 8 | board.ram[a + 1]); }

/* ¿Hay una partida en curso? Ojo: durante el test de RAM del arranque la
   memoria se llena de patrones (00, 11, 22...) y cualquier escritura nuestra
   haría fallar el test, así que exigimos valores exactos y el arranque hecho. */
static int in_game(void) {
    return board.frame > 600 && board.ram[RAM_MODE] == MODE_GAME && board.ram[RAM_PLAYING] == 1;
}

void debug_message(const char *m) {
    snprintf(msg, sizeof msg, "%s", m);
    msg_frames = 120;
    printf("%s\n", m);
}

void debug_message_long(const char *m) {
    debug_message(m);
    msg_frames = 480;
}

/* ---- Diamond Run ----
   Modo dios: ganchos 4-6 (tools/versions.py) en sus tres comprobaciones de
   muerte; en gng_hook.
   Variables encontradas en su RAM (página directa $04): $0499 energía (128 =
   llena; a 0, muere), $049B escena (1-46; la rutina c419 vuelve a 0 al llegar a
   47), $049C vidas de reserva, $04A5 a 1 con créditos esperando a que se
   pulse empezar (pasa a 0 al empezar cada partida, también tras un game over) */
#define DR_ENERGY   0x0499
#define DR_SCENE    0x049B
#define DR_LIVES    0x049C
#define DR_WAITING  0x04A5
#define DR_SCENES   DR_NUM_SCENES
/* Diamantes que faltan para abrir la puerta: $1000 decenas, $1001 unidades
   (un dígito por byte). La rutina cd12 los resta al coger uno; al llegar a 0
   pone $0498 a 1 (puerta abierta) y escribe los dígitos en el marcador
   ($206F, dígito + $2C) */
#define DR_DIAM     0x1000
#define DR_DOOR     0x0498
#define DR_DIAM_TXT 0x206F

static uint8_t prev_waiting, prev_lives, prev_energy;

static void dr_after_frame(uint8_t *ram) {
    /* Escena inicial: en el frame en que se pulsa empezar ($04A5 pasa de 1 a
       0), antes de que el juego dibuje la escena. Solo si va a jugarse la 1:
       al continuar tras un game over en otra escena, se respeta esa */
    if (prev_waiting == 1 && ram[DR_WAITING] == 0 && ram[DR_SCENE] == 1 && dbg.start_level > 0) {
        ram[DR_SCENE] = (uint8_t)(dbg.start_level + 1);
        char m[128];
        snprintf(m, sizeof m, tr(TXT_MSG_START_SCENE), dbg.start_level + 1);
        debug_message(m);
    }
    /* Vidas y energía: solo deshacer lo que el juego RESTA (una vida al morir,
       un punto de energía al gastarse), nunca escribir valores por nuestra
       cuenta: fuera de la partida (continuar, récords) el juego usa la energía
       a su manera, y forzarla allí bloquea el botón de empezar */
    if (ram[0x04AD] == 0) {             /* $04AD: 1 en la demo, 0 desde la primera partida */
        if (dbg.inf_lives && ram[DR_LIVES] + 1 == prev_lives) ram[DR_LIVES] = prev_lives;
        if (dbg.freeze_time && ram[DR_ENERGY] + 1 == prev_energy) ram[DR_ENERGY] = prev_energy;
    }
    /* Coger o devolver diamantes (teclas / y *) */
    if (dbg.diamond_req && ram[0x04AD] == 0 && ram[DR_SCENE] > 0) {
        int n = ram[DR_DIAM] * 10 + ram[DR_DIAM + 1] - dbg.diamond_req;
        if (n < 0) n = 0;
        if (n > 99) n = 99;
        ram[DR_DIAM] = (uint8_t)(n / 10);
        ram[DR_DIAM + 1] = (uint8_t)(n % 10);
        ram[DR_DIAM_TXT] = (uint8_t)(n / 10 + 0x2C);
        ram[DR_DIAM_TXT + 1] = (uint8_t)(n % 10 + 0x2C);
        if (n == 0) ram[DR_DOOR] = 1;
        char m[128];
        snprintf(m, sizeof m, tr(TXT_MSG_DIAMONDS), n);
        debug_message(m);
    }
    dbg.diamond_req = 0;
    prev_lives = ram[DR_LIVES];
    prev_energy = ram[DR_ENERGY];
    prev_waiting = ram[DR_WAITING];
}

void debug_after_frame(void) {
    uint8_t *ram = board.ram;
    if (msg_frames) msg_frames--;       /* el aviso en pantalla se borra en cualquier juego */
    if (version_cur()->hw == HW_DIAMRUN) { dr_after_frame(ram); return; }
    if (!version_is_gng()) return;      /* todo lo de aquí es RAM de Ghosts'n Goblins */
    cam_floor_frame(ram);

    /* Selector de nivel. Al empezar partida se ve la intro (el rapto de la
       princesa), que siempre termina poniendo el nivel a 0. Cuando acaba, $71
       pasa a 1 y en el frame siguiente se prepara el nivel (rutina 6c65, que
       lee $72 para elegir mapa, posición de salida y tiempo). Ese es el momento. */
    if (in_game() && prev_intro == 0 && ram[RAM_INTRO_DONE] == 1 && dbg.start_level > 0) {
        ram[RAM_LEVEL] = (uint8_t)dbg.start_level;
        ram[RAM_CHECKPT] = 0;
        char m[128];
        snprintf(m, sizeof m, tr(TXT_MSG_START_LEVEL), dbg.start_level + 1);
        debug_message(m);
    }

    /* Durante la partida el juego acepta monedas sin sonido ni contador:
       avisamos nosotros */
    unsigned cr = ram16(RAM_CREDITS);
    if (in_game() && cr > prev_credits) {
        char m[128];
        snprintf(m, sizeof m, tr(TXT_MSG_CREDITS), cr);
        debug_message(m);
    }
    prev_credits = cr;

    if (in_game()) {
        /* Cambio de arma en plena partida: $73 decide qué se dispara; la orden
           0800 (rutina 523f) redibuja el icono del arma en el marcador */
        int w = dbg.weapon_req;
        if (dbg.force_weapon >= 0 && ram[RAM_WEAPON] != dbg.force_weapon) w = dbg.force_weapon;
        if (w >= 0 && w < NUM_WEAPONS) {
            ram[RAM_WEAPON] = (uint8_t)w;
            debug_push_command(CMD_DRAW_WEAPON);
            if (dbg.weapon_req >= 0) {
                char m[128];
                snprintf(m, sizeof m, tr(TXT_MSG_WEAPON), debug_weapon_name(w));
                debug_message(m);
            }
        }
        dbg.weapon_req = -1;

        /* Vidas infinitas: no dejar que bajen de 3 */
        if (dbg.inf_lives && ram[RAM_LIVES] > 0 && ram[RAM_LIVES] < 3) ram[RAM_LIVES] = 3;

        /* Tiempo congelado: si el reloj baja un segundo, lo devolvemos.
           Si sube (nivel nuevo o vida nueva), aceptamos el valor nuevo. */
        unsigned t = ram16(RAM_TIME);
        if (dbg.freeze_time && prev_time != 0xFFFF && t + 1 == prev_time) {
            ram[RAM_TIME] = (uint8_t)(prev_time >> 8);
            ram[RAM_TIME + 1] = (uint8_t)prev_time;
            t = prev_time;
        }
        prev_time = t;
    } else {
        prev_time = 0xFFFF;
        dbg.weapon_req = -1;
    }
    prev_intro = ram[RAM_INTRO_DONE];
}

/* ---- dibujo ---- */

/* Fuente propia de 3x5 píxeles (celdas de 4x6), mucho más discreta que la de
   la ROM. Cada carácter: 5 filas de 3 bits (bit 2 = columna izquierda). */
static const struct { char c; uint8_t r[5]; } font3x5[] = {
    {'A',{2,5,7,5,5}}, {'B',{6,5,6,5,6}}, {'C',{3,4,4,4,3}}, {'D',{6,5,5,5,6}},
    {'E',{7,4,6,4,7}}, {'F',{7,4,6,4,4}}, {'G',{3,4,5,5,3}}, {'H',{5,5,7,5,5}},
    {'I',{7,2,2,2,7}}, {'J',{1,1,1,5,2}}, {'K',{5,5,6,5,5}}, {'L',{4,4,4,4,7}},
    {'M',{5,7,7,5,5}}, {'N',{6,5,5,5,5}}, {'O',{2,5,5,5,2}}, {'P',{6,5,6,4,4}},
    {'Q',{2,5,5,6,3}}, {'R',{6,5,6,5,5}}, {'S',{3,4,2,1,6}}, {'T',{7,2,2,2,2}},
    {'U',{5,5,5,5,7}}, {'V',{5,5,5,5,2}}, {'W',{5,5,7,7,5}}, {'X',{5,5,2,5,5}},
    {'Y',{5,5,2,2,2}}, {'Z',{7,1,2,4,7}},
    {'0',{7,5,5,5,7}}, {'1',{2,6,2,2,7}}, {'2',{6,1,2,4,7}}, {'3',{6,1,2,1,6}},
    {'4',{5,5,7,1,1}}, {'5',{7,4,6,1,6}}, {'6',{3,4,7,5,7}}, {'7',{7,1,2,2,2}},
    {'8',{7,5,7,5,7}}, {'9',{7,5,7,1,6}},
    {':',{0,2,0,2,0}}, {'-',{0,0,7,0,0}}, {'+',{0,2,7,2,0}}, {'/',{1,1,2,4,4}}, {'*',{0,5,2,5,0}},
    {'.',{0,0,0,0,2}}, {'(',{1,2,2,2,1}}, {')',{4,2,2,2,4}}, {'=',{0,7,0,7,0}},
    {'!',{2,2,2,0,2}}, {'?',{6,1,2,0,2}}, {'>',{4,2,1,2,4}}, {'<',{1,2,4,2,1}},
};

/* Letra de la fuente pequeña: filas y ancho en píxeles (NULL = espacio) */
static const uint8_t *glyph(int code, int *w) {
    *w = 3;
    if (code >= CYR_BASE) {                         /* cirílico (src/cyr_font.h) */
        int i = code - CYR_BASE;
        if (i < 0 || i >= 32 || !cyr3w[i]) return NULL;
        *w = cyr3w[i];
        return cyr3[i];
    }
    char ch = (char)code;
    if (ch >= 'a' && ch <= 'z') ch = (char)(ch - 32);
    for (size_t i = 0; i < sizeof font3x5 / sizeof font3x5[0]; i++)
        if (font3x5[i].c == ch) return font3x5[i].r;
    return NULL;   /* espacio o desconocido */
}

/* Ancho en píxeles de un texto en la fuente pequeña */
static int text_w(const char *s) {
    int n = 0, mark, w;
    while (*s) { glyph(video_utf8_next(&s, &mark), &w); n += w + 1; }
    return n;
}

static void put(uint32_t *fb, int x, int y, uint32_t rgb) {
    if (x >= 0 && x < SCREEN_W && y >= 0 && y < SCREEN_H) fb[y * SCREEN_W + x] = rgb;
}

/* Texto pequeño en coordenadas de píxel, con sombra para leerse sobre el juego.
   En UTF-8; esta fuente es tan pequeña que las tildes no caben: letra base. */
static void text(uint32_t *fb, int x, int y, const char *s, uint32_t rgb) {
    for (int w; *s; x += w + 1) {
        int mark;
        const uint8_t *g = glyph(video_utf8_next(&s, &mark), &w);
        if (!g) continue;
        for (int r = 0; r < 5; r++)
            for (int cl = 0; cl < w; cl++)
                if (g[r] & ((1 << (w - 1)) >> cl)) {
                    put(fb, x + cl + 1, y + r + 1, 0x000000);
                    put(fb, x + cl, y + r, rgb);
                }
    }
}

static void box(uint32_t *fb, int x0, int y0, int w, int h) {
    for (int y = y0; y < y0 + h; y++)
        for (int x = x0; x < x0 + w; x++)
            if (x >= 0 && x < SCREEN_W && y >= 0 && y < SCREEN_H) {
                uint32_t p = fb[y * SCREEN_W + x];
                fb[y * SCREEN_W + x] = (p >> 1) & 0x7F7F7F;   /* oscurecer a la mitad */
            }
}

#define C_TITLE 0xFFD040
#define C_TEXT  0xE8E8E8
#define C_ON    0x60FF60
#define C_OFF   0xFF7070
#define C_KEY   0x80C0FF

static void dr_panel(uint32_t *fb) {
    const uint8_t *ram = board.ram;
    char s[128];
    int x = 4, y = 26, L = 7;
    box(fb, x - 3, y - 3, 33 * 4 + 6, 9 * L + 4);
    const char *yes = tr(TXT_YES), *no = tr(TXT_NO);
    text(fb, x, y, tr(TXT_P_TITLE), C_TITLE);
    text(fb, x + 23 * 4, y, tr(TXT_P_CLOSE), C_KEY);
    y += L + 2;
    snprintf(s, sizeof s, tr(TXT_P_DR_STATUS), ram[DR_SCENE], ram[DR_LIVES], ram[DR_ENERGY]);
    text(fb, x, y, s, C_TEXT); y += L + 2;
    static const struct { const char *key; int label; } rows[3] = {
        { "L", TXT_MSG_INF_LIVES }, { "T", TXT_MSG_INF_ENERGY }, { "G", TXT_MSG_GOD } };
    const int on[3] = { dbg.inf_lives, dbg.freeze_time, dbg.god };
    for (int i = 0; i < 3; i++, y += L) {
        text(fb, x, y, rows[i].key, C_KEY);
        text(fb, x + 8, y, tr(rows[i].label), C_TEXT);
        text(fb, x + 27 * 4, y, on[i] ? yes : no, on[i] ? C_ON : C_OFF);
    }
    text(fb, x, y, "+ -", C_KEY);
    snprintf(s, sizeof s, tr(TXT_P_NEXT_SCENE), dbg.start_level + 1);
    text(fb, x + 16, y, s, C_TEXT); y += L;
    text(fb, x, y, "/ *", C_KEY);
    text(fb, x + 16, y, tr(TXT_P_DIAMONDS), C_TEXT); y += L;
    text(fb, x, y, "F5 F7", C_KEY);
    text(fb, x + 24, y, tr(TXT_P_STATE), C_TEXT);
}

void debug_draw(uint32_t *fb) {
    char s[128];
    if (dbg.panel && version_cur()->hw == HW_DIAMRUN) dr_panel(fb);
    if (dbg.panel && version_is_gng()) {
        const uint8_t *ram = board.ram;
        unsigned t = ram16(RAM_TIME);
        int x = 4, y = 26, L = 7;               /* bajo el marcador del juego */
        box(fb, x - 3, y - 3, 33 * 4 + 6, 11 * L + 4);
        const char *yes = tr(TXT_YES), *no = tr(TXT_NO);
        text(fb, x, y, tr(TXT_P_TITLE), C_TITLE);
        text(fb, x + 23 * 4, y, tr(TXT_P_CLOSE), C_KEY);
        y += L + 2;
        snprintf(s, sizeof s, tr(TXT_P_STATUS), ram[RAM_LEVEL] + 1,
                 ram[RAM_CHECKPT] ? yes : no, ram[RAM_LIVES]);
        text(fb, x, y, s, C_TEXT); y += L;
        char score[12];
        snprintf(score, sizeof score, "%02X%02X%02X%02X",
                 ram[RAM_SCORE], ram[RAM_SCORE + 1], ram[RAM_SCORE + 2], ram[RAM_SCORE + 3]);
        snprintf(s, sizeof s, tr(TXT_P_TIME), t / 60, t % 60, score);
        text(fb, x, y, s, C_TEXT); y += L;
        snprintf(s, sizeof s, tr(TXT_P_WEAPON_CREDITS), debug_weapon_name(ram[RAM_WEAPON]), ram16(RAM_CREDITS));
        text(fb, x, y, s, C_TEXT); y += L + 2;

        static const struct { const char *key; int label; } rows[3] = {
            { "L", TXT_MSG_INF_LIVES }, { "T", TXT_MSG_FREEZE }, { "G", TXT_MSG_GOD } };
        const int on[3] = { dbg.inf_lives, dbg.freeze_time, dbg.god };
        for (int i = 0; i < 3; i++, y += L) {
            text(fb, x, y, rows[i].key, C_KEY);
            text(fb, x + 8, y, tr(rows[i].label), C_TEXT);
            text(fb, x + 27 * 4, y, on[i] ? yes : no, on[i] ? C_ON : C_OFF);
        }
        text(fb, x, y, "W", C_KEY);
        text(fb, x + 8, y, tr(TXT_P_CHANGE_WEAPON), C_TEXT); y += L;
        text(fb, x, y, "+ -", C_KEY);
        snprintf(s, sizeof s, tr(TXT_P_NEXT_LEVEL), dbg.start_level + 1);
        text(fb, x + 16, y, s, C_TEXT); y += L;
        text(fb, x, y, "F5 F7", C_KEY);
        text(fb, x + 24, y, tr(TXT_P_STATE), C_TEXT);
    }
    if (msg_frames) {
        int w = text_w(msg);
        int x = (SCREEN_W - w) / 2, y = 186;
        box(fb, x - 3, y - 3, w + 6, 11);
        text(fb, x, y, msg, C_TITLE);
    }
}

/* Indicador pequeño arriba a la derecha (REC / PLAY) */
void debug_draw_tag(uint32_t *fb, const char *s, uint32_t rgb, const char *s2) {
    int w = text_w(s), w2 = s2 ? text_w(s2) : 0, y = 4;
    if (w2 > w) w = w2;
    int x = SCREEN_W - w - 5;
    box(fb, x - 3, y - 3, w + 6, s2 ? 18 : 11);
    text(fb, SCREEN_W - 5 - text_w(s), y, s, rgb);
    if (s2) text(fb, SCREEN_W - 5 - w2, y + 7, s2, 0xFFFFFF);      /* debajo, a la derecha */
}

/* ---- guardar / cargar estado ---- */
#define STATE_MAGIC "GNGSAVE3"   /* 3: sonido en estéreo */

/* El estado en memoria (también lo usan las grabaciones de partidas).
   Con 'extra', además lo que recuerdan los trucos entre frames: así una
   grabación se reproduce igual aunque se usen */
typedef struct {
    uint8_t prev_intro, prev_waiting, prev_lives, prev_energy;
    uint32_t prev_credits, prev_time;
} dbg_extra_t;

size_t debug_state_size(int extra) {
    return 8 + sizeof(cpu_t) + sizeof cycles + sizeof irq_line + sizeof(board_t) + SOUND_STATE_SIZE +
           (extra ? sizeof(dbg_extra_t) : 0);
}

#define PUT(x) (memcpy(p, &(x), sizeof(x)), p += sizeof(x))
#define GET(x) (memcpy(&(x), p, sizeof(x)), p += sizeof(x))

void debug_state_write(uint8_t *p, int extra) {
    memcpy(p, STATE_MAGIC, 8); p += 8;
    PUT(c); PUT(cycles); PUT(irq_line); PUT(board);
    sound_save(p); p += SOUND_STATE_SIZE;
    if (extra) {
        dbg_extra_t e = { prev_intro, prev_waiting, prev_lives, prev_energy, prev_credits, prev_time };
        PUT(e);
    }
}

int debug_state_read(const uint8_t *p, size_t n, int extra) {
    if (n != debug_state_size(extra) || memcmp(p, STATE_MAGIC, 8)) return -1;
    if (!sound_state_valid(p + n - SOUND_STATE_SIZE - (extra ? sizeof(dbg_extra_t) : 0))) return -1;
    p += 8;
    board_t b;
    memcpy(&b, p + sizeof c + sizeof cycles + sizeof irq_line, sizeof b);
    if (b.bank < 0 || b.bank > 4) return -1;            /* fichero dañado */
    GET(c); GET(cycles); GET(irq_line); GET(board);
    sound_load(p); p += SOUND_STATE_SIZE;
    if (extra) {
        dbg_extra_t e;
        GET(e);
        prev_intro = e.prev_intro; prev_waiting = e.prev_waiting;
        prev_lives = e.prev_lives; prev_energy = e.prev_energy;
        prev_credits = e.prev_credits; prev_time = e.prev_time;
    } else {
        prev_intro = board.ram[RAM_INTRO_DONE];
        prev_time = 0xFFFF;
    }
    mem.cam_floor_reset = 1;    /* sin saber dónde empezó el tramo: el tope de ahora */
    return 0;
}

int debug_save_state(const char *path) {
    static uint8_t buf[1 << 16];
    size_t n = debug_state_size(0);
    FILE *f = n <= sizeof buf ? fopen(path, "wb") : NULL;
    if (!f) { debug_message(tr(TXT_MSG_CANT_SAVE)); return -1; }
    debug_state_write(buf, 0);
    int ok = fwrite(buf, 1, n, f) == n;
    if (fclose(f) || !ok) { debug_message(tr(TXT_MSG_CANT_SAVE)); return -1; }
    debug_message(tr(TXT_MSG_SAVED));
    return 0;
}

int debug_load_state(const char *path) {
    static uint8_t buf[1 << 16];
    FILE *f = fopen(path, "rb");
    if (!f) { debug_message(tr(TXT_MSG_NO_STATE)); return -1; }
    size_t n = fread(buf, 1, sizeof buf, f);
    fclose(f);
    if (debug_state_read(buf, n, 0)) { debug_message(tr(TXT_MSG_BAD_STATE)); return -1; }
    debug_message(tr(TXT_MSG_LOADED));
    return 0;
}
