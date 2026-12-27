/*
 * video.c - El chip de vídeo de la placa, en C.
 * Traducción directa de tools/render_frame.py (validado contra MAME).
 *
 * Orden de dibujo: fondo con scroll -> sprites -> parte delantera del fondo
 * (tapa a los sprites) -> capa de texto.
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

#include "runtime.h"
#include "video.h"
#include "debug.h"
#include "version.h"
#include "menu_font.h"
#include "cyr_font.h"

static uint8_t chars[1024][8][8];
static uint8_t tiles[1024][16][16];
static uint8_t sprites[1024][16][16];

int video_init(const char *gfx_path) {
    FILE *f = fopen(gfx_path, "rb");
    if (!f) return -1;
    int ok = fread(chars, sizeof chars, 1, f) == 1 &&
             fread(tiles, sizeof tiles, 1, f) == 1 &&
             fread(sprites, sizeof sprites, 1, f) == 1;
    fclose(f);
    return ok ? 0 : -1;
}

static uint32_t palette_rgb(int i) {
    uint8_t rg = board.palette[i];          /* 3800+i: RRRRGGGG */
    uint8_t bx = board.palette[0x100 + i];  /* 3900+i: BBBBxxxx */
    uint32_t r = (rg >> 4) * 17, g = (rg & 15) * 17, b = (bx >> 4) * 17;
    return r << 16 | g << 8 | b;
}

void video_render(uint32_t *fb) {
    static uint8_t pen[256][256];       /* índice de color de cada píxel */
    static uint8_t front[256][256];     /* fondo que tapa a los sprites */
    const uint8_t *ram = board.ram;
    int sx = board.scroll[0] | board.scroll[1] << 8;
    int sy = board.scroll[2] | board.scroll[3] << 8;

    /* 1. Fondo: 32x32 tiles de 16x16 (512x512), ordenado por columnas, con scroll */
    for (int y = 0; y < 256; y++) {
        int my = (y + sy) & 511;
        for (int x = 0; x < 256; x++) {
            int mx = (x + sx) & 511;
            int i = (mx >> 4) * 32 + (my >> 4);
            uint8_t attr = ram[0x2C00 + i];
            int code = ram[0x2800 + i] | (attr & 0xC0) << 2;
            int tx = mx & 15, ty = my & 15;
            if (attr & 0x10) tx = 15 - tx;
            if (attr & 0x20) ty = 15 - ty;
            uint8_t p = tiles[code][ty][tx];
            pen[y][x] = (attr & 7) * 8 + p;
            front[y][x] = (attr & 0x08) && p != 0 && p != 6;
        }
    }

    /* 2. Sprites (búfer copiado en el vblank), del último al primero */
    for (int offs = 0x200 - 4; offs >= 0; offs -= 4) {
        const uint8_t *s = board.sprite_buf + offs;
        uint8_t attr = s[1];
        int code = s[0] | (attr << 2 & 0x300);
        int col = 0x40 + ((attr >> 4) & 3) * 16;
        int px0 = s[3] - ((attr & 1) ? 0x100 : 0), py0 = s[2];
        for (int py = 0; py < 16; py++) {
            int y = py0 + py;
            if (y < 0 || y > 255) continue;
            int ty = (attr & 0x08) ? 15 - py : py;
            for (int px = 0; px < 16; px++) {
                int x = px0 + px;
                if (x < 0 || x > 255) continue;
                int tx = (attr & 0x04) ? 15 - px : px;
                uint8_t p = sprites[code][ty][tx];
                if (p != 15 && !front[y][x]) pen[y][x] = col + p;
            }
        }
    }

    /* 3. Texto: 32x32 caracteres de 8x8, ordenado por filas */
    for (int i = 0; i < 0x400; i++) {
        uint8_t attr = ram[0x2400 + i];
        int code = ram[0x2000 + i] | (attr & 0xC0) << 2;
        int col = 0x80 + (attr & 0x0F) * 4;
        int y0 = (i >> 5) * 8, x0 = (i & 31) * 8;
        for (int ty = 0; ty < 8; ty++)
            for (int tx = 0; tx < 8; tx++) {
                int cx = (attr & 0x10) ? 7 - tx : tx;
                int cy = (attr & 0x20) ? 7 - ty : ty;
                uint8_t p = chars[code][cy][cx];
                if (p != 3) pen[y0 + ty][x0 + tx] = col + p;
            }
    }

    uint32_t pal[256];
    for (int i = 0; i < 256; i++) pal[i] = palette_rgb(i);
    /* Pantalla girada (DIP "Flip Screen" o mueble de mesa con el jugador 2):
       el hardware da la vuelta a la imagen entera, 180 grados */
    for (int y = 0; y < SCREEN_H; y++)
        for (int x = 0; x < SCREEN_W; x++)
            fb[y * SCREEN_W + x] = board.flip ? pal[pen[255 - (y + 16)][255 - x]]
                                              : pal[pen[y + 16][x]];
}

/* ---- Modo 16:9 ---------------------------------------------------- */

extern uint32_t bg_cols_written;
#define NO_COL (-0x7FFFFFFF)
static int world_x;             /* scroll horizontal sin dar la vuelta a los 512 */
static int last_sx = -1;
static int col_world[32];       /* columna del nivel que hay en cada columna del mapa */
static int wide_ok;             /* hay partida y se puede ampliar */
/* Límites del nivel en X absoluta. $58-$59: scroll mínimo (avanza con la
   partida; se toma el de cuando se dibuja la pantalla entera, al empezar o
   reaparecer); $5A-$5B: scroll máximo (el borde izquierdo de la última
   pantalla). Fuera de ahí el mapa tiene trozos de otros niveles. */
static int level_x0, level_x1;

static int map_check(void);
static int row_adj;             /* corrección de fila del mapa (ver map_check) */
static int map_fresh;            /* el mapa ha cuadrado en ESTE frame (no solo «aguantando») */
static int wide_n, wide_bad;     /* última comprobación (para investigar: video_wide_stats) */
static int map_trusted;          /* el mapa de la ROM coincide con la pantalla */
static int hold;                 /* frames que se aguanta map_trusted si falla */
static int floor_div16(int v) { return v >= 0 ? v / 16 : -((15 - v) / 16); }

void video_wide_track(void) {
    const uint8_t *ram = board.ram;
    int sx = (board.scroll[0] | board.scroll[1] << 8) & 511;
    uint32_t m = bg_cols_written;
    bg_cols_written = 0;
    int game = ram[0x02] == 2 && ram[0x28] == 1;
    if (last_sx < 0 || !game) {
        for (int c = 0; c < 32; c++) col_world[c] = NO_COL;
        row_adj = 0;
        world_x = sx;
    } else {
        world_x += ((sx - last_sx + 256) & 511) - 256;
    }
    last_sx = sx;
    wide_ok = game;
    /* Se amplía solo si el mapa de la ROM coincide con la pantalla (así las
       pantallas fijas, como la del mapa al reaparecer, quedan con bandas).
       Si falla un momento suelto (cambio de bloque) se aguantan 8 frames,
       para que los márgenes no parpadeen. */
    map_fresh = game && board.ram[0x71] != 0 && map_check();
    if (map_fresh) hold = 8;
    else if (hold > 0 && game) hold--;
    else hold = 0;
    map_trusted = hold > 0;
    level_x1 = (ram[0x5A] << 8 | ram[0x5B]) + SCREEN_W;
    if (!game) level_x0 = 0;
    if (!game || !m) return;
    int n = 0;
    for (uint32_t t = m; t; t &= t - 1) n++;
    if (n >= 16) {                       /* pantalla redibujada entera */
        for (int c = 0; c < 32; c++) col_world[c] = NO_COL;
        level_x0 = ram[0x58] << 8;
        hold = map_trusted = map_fresh = map_check();
        if (hold) hold = 8;
    }
    /* Cada columna escrita es, de las 32 posibles con su número, la que cae
       entre 208 píxeles a la izquierda y 304 a la derecha de la pantalla */
    int base = floor_div16(world_x - 208);
    for (int c = 0; c < 32; c++)
        if (m & (1u << c)) col_world[c] = base + (((c - base) % 32) + 32) % 32;
}

/* Mapa del nivel en la ROM (rutinas 8262/8328 y 86b1 del juego):
   - banco 2: el nivel es una cuadrícula de bloques de 256x256 píxeles (32 de
     ancho; las filas, de 0x20 en 0x20 bytes); $6c-$6d apunta al bloque de la
     izquierda de la pantalla (cambia cuando el scroll pasa de 239 en 256).
     En 4200 + bloque*2, la dirección de los metatiles de ese bloque.
   - banco 0: cada bloque son 8x8 metatiles de 32x32 (4000 + bloque*0x40,
     por columnas).
   - banco 1: cada metatile, 8 bytes: códigos de los 4 tiles de 16x16 y sus
     atributos.
   - en vídeo cada columna se copia de abajo arriba desde un búfer de 3
     bloques de alto; $064e da el desplazamiento vertical.
   Como en algunos sitios el formato o la posición vertical cambian, cada
   frame se comprueba la decodificación contra lo que hay en pantalla; solo
   si coincide se usa para el margen derecho. */
static int map_ax;              /* X absoluta del borde izquierdo de la pantalla */
/* Corrección de fila (en tiles): mientras la cámara sube o baja, el juego
   cambia el puntero al mapa, $064e y el scroll en frames distintos, y durante
   unos frames el búfer queda un bloque (16 filas) desplazado. Si la lectura
   normal no cuadra se prueban esos desplazamientos y se usa el que cuadre. */

static const uint8_t *rom_bank(int b) { return board_rom() + 0x10000 + b * 0x2000 - 0x4000; }

/* Dos retoques al mapa en el modo A (wide_edges = 4), que en la placa están así:
   - nivel 2: al principio, sobre el agua, asoma medio arbusto del final del nivel 1. Se quita;
   - nivel 6: el piso más alto de la derecha acaba dos tiles antes de la pared, y Arthur se cae al
     de abajo. Se alarga hasta ella. */
enum { BUSH = 0x01B4, BUSH_T = 224, BUSH_UP = 3, FLOOR = 0x0105, FLOOR_T = 490, FLOOR_UP = 159 };
static int fix_on(void) { return wide_objects && wide_edges > 3; }
static void fix_tile(int T, int up, uint8_t *code, uint8_t *attr) {
    int k = *attr << 8 | *code;
    if (T == BUSH_T && up == BUSH_UP && k == BUSH) *code = *attr = 0;
    if (up == FLOOR_UP && ((T == FLOOR_T && k == 0x119D) || (T == FLOOR_T + 1 && k == 0x019E))) { *code = FLOOR & 255; *attr = FLOOR >> 8; }
}
static int map_tile(int X, int r, uint8_t *code, uint8_t *attr) {
    const uint8_t *ram = board.ram;
    int ptr = ram[0x6c] << 8 | ram[0x6d];
    /* Fila del búfer: de abajo arriba; si la pantalla cruza la fila 31 del
       mapa de vídeo (scroll vertical), las filas de antes del cruce están
       una vuelta (32 filas) más arriba */
    int sy = (board.scroll[2] | board.scroll[3] << 8) & 511;
    int top = ((16 + sy) & 511) >> 4, bottom = ((239 + sy) & 511) >> 4;
    int j = (ram[0x064e] & 0x10) + 31 - r + row_adj;   /* el resto de $064e no cuenta */
    /* (se cuenta la fila de abajo a medio ver: si es justo la que cruza, antes
       quedaba fuera y salía mal) */
    if (bottom < top && r >= top) j += 32;
    if (j < 0 || j >= 48 || X < 0) return -1;
    int g = j >> 4, w = j & 15;
    int T = X >> 4, col = T & 15;
    int maddr = (ptr & 0xFE00) | ((ptr + (g - 1) * 0x20) & 0x1E0) | ((T >> 4) & 0x1F);
    if (maddr < 0x4000 || maddr > 0x41FF) return -1;
    const uint8_t *b2 = rom_bank(2);
    int blk = b2[maddr];
    int mb = b2[0x4200 + blk * 2] << 8 | b2[0x4201 + blk * 2];
    int id = rom_bank(0)[0x4000 + blk * 0x40 + (col / 2) * 8 + w / 2];
    int rec = mb + id * 8;
    if (rec < 0x4000 || rec > 0x5FF8) return -1;
    int h = (col & 1) * 2 + (w & 1);
    *code = rom_bank(1)[rec + h];
    *attr = rom_bank(1)[rec + 4 + h];
    if (fix_on()) fix_tile(T & 511, ((maddr & 0x1E0) >> 5) * 16 + w, code, attr);
    return 0;
}

/* ---- Pasados los extremos de cada nivel ----
   En la ROM lo siguiente es otro nivel, así que se sigue con piedra, hierba o agua del propio.
   La misma regla vale para lo que se ve en los márgenes y para lo que Arthur pisa. */
static const int lev_x0[7] = { 0, 3584, 0, 3584, 6656, 7424, 7936 }, lev_x1[7] = { 3584, 7168, 3584, 6656, 7424, 7936, 8192 };

/* Fila del mapa (de abajo arriba) de una fila de la memoria de vídeo; -1 si no se ve */
static int map_up(int r) {
    const uint8_t *ram = board.ram;
    int ptr = ram[0x6c] << 8 | ram[0x6d], sy = (board.scroll[2] | board.scroll[3] << 8) & 511;
    int j = (ram[0x064e] & 0x10) + 31 - r + row_adj;
    if (((239 + sy) & 511) >> 4 < ((16 + sy) & 511) >> 4 && r >= ((16 + sy) & 511) >> 4) j += 32;
    return j < 0 || j >= 48 ? -1 : (((ptr + ((j >> 4) - 1) * 0x20) & 0x1E0) >> 5) * 16 + (j & 15);
}
static int map_at(int T, int up, uint8_t *code, uint8_t *attr) {        /* columna de 16 px y fila del mapa */
    const uint8_t *b2 = rom_bank(2);
    int blk = b2[0x4000 | (up >> 4 & 15) << 5 | (T >> 4 & 31)];
    int rec = (b2[0x4200 + blk * 2] << 8 | b2[0x4201 + blk * 2]) + rom_bank(0)[0x4000 + blk * 0x40 + (T & 15) / 2 * 8 + (up & 15) / 2] * 8;
    if (rec < 0x4000 || rec > 0x5FF8) return -1;
    int h = (T & 1) * 2 + (up & 1);
    *code = rom_bank(1)[rec + h];
    *attr = rom_bank(1)[rec + 4 + h];
    return 0;
}
static int edge_tile(int X, int r, uint8_t *code, uint8_t *attr) {
    int lev = board.ram[0x72];
    if (lev > 6 || (X >= lev_x0[lev] && X < lev_x1[lev])) return map_tile(X, r, code, attr);
    int left = X < lev_x0[lev], T = floor_div16(X), T0 = lev_x0[lev] / 16, T1 = lev_x1[lev] / 16;
    *code = *attr = 0;
    if (lev == 0 && left) {                 /* la colina sigue: sus piezas también están al final de la grande, una fila más arriba */
        X += X >= -16 ? 1104 : 1056;
        return r >= 13 ? map_tile(X, r, code, attr) : r < 1 ? 0 : map_tile(X, r - 1, code, attr);
    }
    if (lev == 0) {                         /* tras el muro de la puerta, solo la noche y la hierba */
        int e = map_tile(X - 64, r, code, attr);
        if (!e && r < 13 && !(*code == 6 && !(*attr & 0xC0))) *code = *attr = 0;
        return e;
    }
    if (lev == 1) {
        if (!left) return map_tile(X - 32 * ((X - lev_x1[1]) / 32 + 1), r, code, attr);     /* la roca se repite */
        int e = map_tile(2 * lev_x0[1] - 1 - X, r, code, attr);                              /* el agua, en espejo */
        if (!e && (*code == 180 || (wide_edges > 3 && !*code))) *code = *attr = 0;      /* medio arbusto del nivel 1 */
        else *attr ^= 0x10;
        return e;
    }
    if (lev < 4) return map_tile(left ? X + 32 * ((lev_x0[lev] - X + 31) / 32) : X - (lev == 2 ? 208 : 224), r, code, attr);
    /* el castillo: su misma piedra, de dos en dos columnas */
    static const int band[3] = { 2, 6, 10 }, rows[3] = { 80, 80, 16 };
    int up = map_up(r), base = band[lev - 4] * 16, n = rows[lev - 4], in = left ? T0 : T1 - 1;
    if (up < 0) return -1;
    int row = n - 1 - (up - base), pair = left ? T0 + ((T - T0) & 1) : T1 - 2 + ((T - T1) & 1), first = T0 + ((T - (left ? T0 : T1)) & 1);
    #define AT(t, w) map_at(t, base + n - 1 - (w), code, attr)
    if (lev == 6 || row < 0 || row >= n) return map_at(in, up, code, attr);
    if (lev == 4 && !left && row == 17) return AT(in, row);     /* el canto de la roca: se pisa */
    if (lev == 4) return (left ? row >= 72 : row >= 12 && row < 17) ? AT(pair, row) : AT(T0 + ((T - T0) & 1), row & 1);
    if (row < (left ? 58 : 57)) return AT(in, row);
    if (row == (left ? 58 : 57)) return AT(first, 58);          /* lo alto de la roca */
    return left && row >= 72 ? AT(pair, row) : AT(T1 - 2 + ((T - T1) & 1), 74 + (row & 1));
    #undef AT
}
/* La regla del remaster M5 (grabaciones con wide_edges = 1) */
static int old_edge(int lev, int X) {
    static const int back[7] = { 64, 32, 208, 224, 0, 0, 0 };
    if (X < lev_x0[lev]) return lev == 2 || lev == 3 ? X + 32 * ((lev_x0[lev] - X + 31) / 32) : 2 * lev_x0[lev] - 16 - X;
    if (X >= lev_x1[lev]) return back[lev] ? X - back[lev] * ((X - lev_x1[lev]) / back[lev] + 1) : 2 * lev_x1[lev] - 16 - X;
    return X;
}


/* Investigación (gng_headless): tile del mapa del nivel a `off` píxeles del
   borde izquierdo de la pantalla, fila r del mapa de vídeo */
int video_map_tile_rel(int off, int r, uint8_t *code, uint8_t *attr) {
    return map_tile(map_ax + off, r, code, attr);
}

/* Tiles animados (ventanas y fuegos de la casa del nivel 2...): el juego
   cambia el código del tile en vídeo y el mapa tiene el fotograma base. Lo
   que se ve en pantalla dice qué fotograma toca ahora, y se aplica igual en
   los márgenes. */
#define MAX_ANIM 32
static uint16_t anim_from[MAX_ANIM], anim_to[MAX_ANIM];   /* atributo<<8 | código */
static uint8_t anim_mixed[MAX_ANIM];    /* en pantalla hay varios fotogramas a la vez (ventanas que se
                                           abren cada una por su cuenta): en los márgenes, el del mapa */
static int n_anim;

static void map_anim(uint8_t *code, uint8_t attr) {
    uint16_t k = (uint16_t)(attr << 8 | *code);
    for (int i = 0; i < n_anim; i++)
        if (anim_from[i] == k) { if (!anim_mixed[i]) *code = (uint8_t)anim_to[i]; return; }
}

/* ¿Coincide lo decodificado con el fondo de la pantalla? Las únicas
   diferencias admitidas son de tiles animados (mismo atributo, mismo código
   base siempre con el mismo fotograma). */
static int map_check_at(void) {
    const uint8_t *ram = board.ram;
    int sx = (board.scroll[0] | board.scroll[1] << 8) & 511;
    int sy = (board.scroll[2] | board.scroll[3] << 8) & 511;
    /* X del borde izquierdo: la de la cámara ($9c-$9d) corregida con el
       scroll del hardware, que va un frame por detrás; el bloque, el del
       puntero al mapa, que apunta al de la cámara + 16 (cambia a la vez que
       ella, al pasar de 239 a 240 dentro del bloque). Antes se deducía todo del scroll y, con la
       cámara justo en 239, el bloque salía uno de más: márgenes en 4:3 si
       el caballero se paraba ahí. */
    int cam = ram[0x9c] << 8 | ram[0x9d];
    int xs = cam + ((sx - cam + 256) & 511) - 256;
    map_ax = xs + 256 * ((ram[0x6d] - ((cam + 16) >> 8)) & 0x1F);
    int n = 0, bad = 0;
    n_anim = 0;
    for (int x = 8; x < SCREEN_W - 8; x += 16) {
        int ci = ((sx + x) & 511) >> 4;
        for (int y = 16; y < 240; y += 16) {
            int r = ((y + sy) & 511) >> 4;
            uint8_t vc = ram[0x2800 + ci * 32 + r], va = ram[0x2C00 + ci * 32 + r], dc, da;
            if (!vc && !va) continue;
            n++;
            if (map_tile(map_ax + x, r, &dc, &da) < 0 || da != va) { bad++; continue; }
            if (dc == vc) continue;
            uint16_t from = (uint16_t)(da << 8 | dc), to = (uint16_t)(va << 8 | vc);
            if (fix_on() && from == FLOOR && to == 0x019E) continue;    /* el piso de fix_tile, aún sin poner: no es una animación */
            int i = 0;
            while (i < n_anim && anim_from[i] != from) i++;
            /* El mismo tile base con otro fotograma: es animación de verdad
               (cada ventana va a su ritmo), no un mapa mal leído. Antes contaba
               como fallo y los márgenes se iban a negro unos frames. */
            if (i < n_anim) { if (anim_to[i] != to) anim_mixed[i] = 1; continue; }
            if (n_anim == MAX_ANIM) { bad++; continue; }
            anim_mixed[n_anim] = 0;
            anim_from[n_anim] = from;
            anim_to[n_anim++] = to;
        }
    }
    wide_n = n; wide_bad = bad;
    if (getenv("GNG_MAPDIAG") && bad * 20 > n && n >= 20) {     /* investigación: columnas que no cuadran */
        printf("MD %u cam=%d sx=%d ax=%d ptr6d=%02x adj=%d malas:", board.frame, cam, sx, map_ax, ram[0x6d], row_adj);
        for (int x = 8; x < SCREEN_W - 8; x += 16) {
            int ci = ((sx + x) & 511) >> 4, b2 = 0, n2 = 0;
            for (int y = 16; y < 240; y += 16) {
                int r = ((y + sy) & 511) >> 4;
                uint8_t vc = ram[0x2800 + ci * 32 + r], va = ram[0x2C00 + ci * 32 + r], dc, da;
                if (!vc && !va) continue;
                n2++;
                if (map_tile(map_ax + x, r, &dc, &da) < 0 || da != va) b2++;
            }
            printf(" %d/%d", b2, n2);
        }
        printf("\n");
    }
    /* Se toleran unos pocos tiles distintos (el juego cambia alguno: puertas,
       cosas que se rompen, filas a medio dibujar); si el mapa estuviera mal
       leído fallarían casi todos */
    return n >= 20 && bad * 20 <= n;
}

static int map_check(void) {
    static const int adj[] = { 0, 16, -16, 32, -32 };
    int keep = row_adj;
    /* Lo normal es sin corrección: si cuadra así, se usa aunque también
       cuadrase la anterior. Si no, se mantiene la que funcionaba (no se
       queda pegada una corrección vieja que cuadra en pantalla por
       casualidad pero no en el margen: al empezar la partida, el margen
       derecho enseñaba el monte de la izquierda). */
    row_adj = 0;
    if (map_check_at()) return 1;
    row_adj = keep;
    if (keep && map_check_at()) return 1;
    for (unsigned k = 0; k < sizeof adj / sizeof adj[0]; k++) {
        if (adj[k] == keep) continue;
        row_adj = adj[k];
        if (map_check_at()) return 1;
    }
    row_adj = keep;
    map_check_at();                 /* deja las estadísticas de la lectura normal */
    return 0;
}

/* ---- 16:9 corregido ----
   El juego guarda 512 píxeles de fondo y solo escribe la columna que está a
   punto de entrar en pantalla; fuera de la vista quedan restos de otra parte
   del nivel. En la placa daba igual (nadie mira ahí), pero con los márgenes
   ampliados los enemigos de los márgenes buscan en ese fondo el suelo y las
   paredes: los Big Man flotaban o se salían de la casa. En este modo, antes
   de cada frame se escriben en el fondo del juego las columnas de los dos
   márgenes (solo las que no se ven en la pantalla de la placa), sacadas del
   mapa del nivel. Es lo mismo que el juego escribiría al llegar ahí, y el
   juego redibuja él solo la columna que entra, avance o retroceda.
   Empezó siendo el modo B; desde 2026.12.27 (wide_edges = 2) va siempre en el A. */
int wide_fix;
void (*fill_log)(int idx, uint8_t code, uint8_t attr);   /* investigación */

void video_map_refresh(void) { map_check(); }      /* investigación (gng_headless) */

static int fill_cam = -1, fill_level = -1, fill_wait;     /* lo que recuerda video_wide_fill */
enum { HOUSE_X0 = 5184, HOUSE_X1 = 5760 };      /* la casa de los Big Man, en el mapa */
void video_wide_fill(void) {
    if (board_hw != 0 || !version_is_gng() || board.flip) return;
    /* Tras un cambio de escena (empezar un nivel, reaparecer, la demo) el
       juego redibuja todo: se espera medio segundo antes de volver a rellenar */
    int cam = board.ram[0x9c] << 8 | board.ram[0x9d], level = board.ram[0x72];
    if (board.ram[0x28] != 1 || level != fill_level || fill_cam < 0 || cam - fill_cam > 32 || fill_cam - cam > 32)
        fill_wait = 30;
    /* Mientras carga, el fondo ya es el del sitio nuevo y la cámara sigue donde murió Arthur */
    if (wide_edges > 1 && ((board.ram[0x08] != 1 && board.ram[0x08] != 2) || board.ram[0x0B] == 0)) fill_wait = 30;
    fill_cam = cam; fill_level = level;
    if (fill_wait) { fill_wait--; return; }
    if (!map_check()) return;                   /* mapa dudoso: no tocar nada */
    if (row_adj) return;                        /* subiendo o bajando a medias: tampoco */
    if (fill_log) fill_log(-1, 0, 0);           /* investigación: empieza otro relleno */
    uint8_t *ram = board.ram;
    int sx = (board.scroll[0] | board.scroll[1] << 8) & 511;
    /* Solo las filas a la altura de la pantalla (las que map_check acaba de
       comprobar): por encima y por debajo la lectura del mapa no es fiable y
       el juego no las redibuja al bajar o subir */
    int sy = (board.scroll[2] | board.scroll[3] << 8) & 511;
    uint8_t row_ok[32] = { 0 };
    for (int y = 16; y < 240; y += 8) row_ok[((y + sy) & 511) >> 4] = 1;
    for (int side = 0; side < 2; side++) {
        /* tiles enteros fuera de la pantalla de la placa (x < 0 o x > 255),
           hasta cubrir el margen */
        int t0 = floor_div16(map_ax - WIDE_MARGIN - 15), t1 = floor_div16(map_ax - 1);
        if (side) { t0 = floor_div16(map_ax + 256 + 15); t1 = floor_div16(map_ax + 255 + WIDE_MARGIN + 15); }
        for (int T = t0; T <= t1; T++) {
            int x = T * 16 - map_ax;                /* borde izquierdo del tile en la pantalla */
            if (side == 0 && x + 15 >= 0) continue;
            if (side == 1 && x <= 255) continue;
            /* La casa de los Big Man (nivel 2): sin suelo en los márgenes, como en la placa. Con él
               andaban ya antes de entrar en la pantalla y salían más por la izquierda, al aire */
            if (wide_edges > 2 && level == 1 && T * 16 >= HOUSE_X0 && T * 16 < HOUSE_X1) continue;
            int ci = ((x + sx) & 511) >> 4;
            for (int r = 0; r < 32; r++) {
                uint8_t c8, a8;
                if (!row_ok[r]) continue;
                if ((wide_edges > 1 ? edge_tile(T * 16, r, &c8, &a8) : map_tile(T * 16, r, &c8, &a8)) < 0) continue;
                map_anim(&c8, a8);
                ram[0x2800 + ci * 32 + r] = c8;
                ram[0x2C00 + ci * 32 + r] = a8;
                if (fill_log) fill_log(ci * 32 + r, c8, a8);
            }
        }
    }
}

int video_edge_ok;
static int edge_cam = -1;               /* la cámara del frame anterior, si ya se jugaba */
void video_edge_fill(void) {
    int was = edge_cam;
    video_edge_ok = 0;
    edge_cam = -1;
    if (board_hw != 0 || !version_is_gng() || board.flip) return;
    uint8_t *ram = board.ram;
    int lev = ram[0x72];
    if (ram[0x28] != 1 || (ram[0x08] != 1 && ram[0x08] != 2) || ram[0x0B] == 0 || lev > 6) return;
    int cam = ram[0x9C] << 8 | ram[0x9D], at = (int16_t)((ram[0x0506] << 8 | ram[0x0507]) - cam);
    /* En el primer frame tras reaparecer Arthur ya está en su sitio y la cámara aún donde murió:
       se escribía en mitad de la pantalla */
    edge_cam = cam;
    if (wide_edges > 1 && (was < 0 || cam - was > 16 || was - cam > 16)) return;
    if (at >= 32 && at <= 224) return;          /* no está cerca de un borde */
    /* (siempre desde cero: lo que se escribe aquí lo usa el juego, y una grabación tiene que dar lo mismo) */
    int keep = row_adj;
    row_adj = 0;
    if (!map_check()) { row_adj = keep; return; }
    /* (en el castillo, antes, solo la primera columna de fuera: la siguiente era reflejada y tenía
       escalones por los que caerse; ahora sigue recta) */
    video_edge_ok = wide_edges < 2 && (lev == 4 || lev == 5) ? EDGE_EXTRA - 16 : EDGE_EXTRA;
    int side = at > 128, sx = (board.scroll[0] | board.scroll[1] << 8) & 511, sy = (board.scroll[2] | board.scroll[3] << 8) & 511;
    int t0 = side ? floor_div16(map_ax + 256 + 15) : floor_div16(map_ax - EDGE_EXTRA - 24);
    int t1 = side ? floor_div16(map_ax + 255 + EDGE_EXTRA + 24) : floor_div16(map_ax) - 1;
    uint8_t row_ok[32] = { 0 };
    for (int y = 16; y < 240; y += 8) row_ok[((y + sy) & 511) >> 4] = 1;
    for (int T = t0; T <= t1; T++) {
        int X = T * 16, ci = ((X - map_ax + sx) & 511) >> 4;
        for (int r = 0; r < 32; r++) {
            uint8_t code, attr;
            if (!row_ok[r] || (wide_edges > 1 ? edge_tile(X, r, &code, &attr) : map_tile(old_edge(lev, X), r, &code, &attr)) < 0) continue;
            map_anim(&code, attr);
            ram[0x2800 + ci * 32 + r] = code;
            ram[0x2C00 + ci * 32 + r] = attr;
        }
    }
    row_adj = keep;
}

/* Los retoques de fix_tile, en la memoria de vídeo: al acabar el frame, para que se vean y se pisen
   desde el primero. En la placa (4:3 y PLACA) no se toca nada */
void video_map_fix(void) {
    uint8_t *ram = board.ram;
    if (!fix_on() || board_hw != 0 || !version_is_gng() || board.flip || ram[0x02] != 2 || ram[0x28] != 1) return;
    if (ram[0x72] == 1)                         /* (ese tile no sale en ningún otro sitio del nivel 2) */
        for (int i = 0; i < 0x400; i++)
            if (ram[0x2800 + i] == (BUSH & 255) && ram[0x2C00 + i] == BUSH >> 8) ram[0x2800 + i] = ram[0x2C00 + i] = 0;
    int cam = ram[0x9C] << 8 | ram[0x9D];
    if (ram[0x72] != 5 || edge_cam < 0 || cam - edge_cam > 16 || edge_cam - cam > 16 || cam < FLOOR_T * 16 - 288) return;
    int keep = row_adj;
    row_adj = 0;
    if (map_check()) {
        int sx = (board.scroll[0] | board.scroll[1] << 8) & 511, sy = (board.scroll[2] | board.scroll[3] << 8) & 511;
        for (int y = 16; y < 240; y += 8) {
            int r = ((y + sy) & 511) >> 4;
            if (map_up(r) != FLOOR_UP) continue;
            for (int T = FLOOR_T; T < FLOOR_T + 2; T++) {
                int i = (((T * 16 - map_ax + sx) & 511) >> 4) * 32 + r;
                fix_tile(T, FLOOR_UP, &ram[0x2800 + i], &ram[0x2C00 + i]);
            }
        }
    }
    row_adj = keep;
}

/* Caché de los tiles de los márgenes, por posición en el nivel (X a partir del
   scroll acumulado, que no salta) y fila del mapa de vídeo. Se llena en los
   frames en que el mapa cuadra; en los pocos frames en que no (el juego a
   medio cambiar de bloque al subir o bajar) se usa lo guardado en vez de leer
   el mapa con datos a medias, que daba un destello de tiles equivocados. */
#define DCACHE_COLS 64
static struct { int tx; uint32_t stamp; uint8_t code, attr; } dcache[DCACHE_COLS][32];

static int margin_tile(int x, int my, uint8_t *code, uint8_t *attr) {
    int T = floor_div16(world_x + x), r = my >> 4;
    int slot = T & (DCACHE_COLS - 1);
    if (map_fresh) {
        int X = map_ax + x;
        if (edge_tile(X, r, code, attr) < 0) return -1;
        map_anim(code, *attr);
        dcache[slot][r].tx = T;
        dcache[slot][r].stamp = board.frame;
        dcache[slot][r].code = *code;
        dcache[slot][r].attr = *attr;
        return 0;
    }
    if (dcache[slot][r].tx != T || board.frame - dcache[slot][r].stamp > 16) return -1;
    *code = dcache[slot][r].code;
    *attr = dcache[slot][r].attr;
    return 0;
}

static void render_side(uint32_t *out, int x0, int x1, const uint32_t *pal) {
    static uint8_t pen[256][WIDE_MARGIN], front[256][WIDE_MARGIN], ok[256][WIDE_MARGIN];
    const uint8_t *ram = board.ram;
    int sx = board.scroll[0] | board.scroll[1] << 8;
    int sy = board.scroll[2] | board.scroll[3] << 8;
    int w = x1 - x0;
    /* Fondo: solo las columnas que sabemos que son de este sitio del nivel */
    for (int y = 16; y < 240; y++) {
        int my = (y + sy) & 511;
        for (int i = 0; i < w; i++) {
            int x = x0 + i;
            int k = floor_div16(world_x + x);
            int mx = (x + sx) & 511;
            int ci = mx >> 4;
            /* Siempre del mapa de la ROM (cuando coincide con la pantalla): lo
               que ya dibujó el juego fuera de la vista puede estar a medias
               (al subir o bajar solo redibuja filas de 256 de ancho) */
            int X = map_ax + x;
            int use_map = 1;
            ok[y][i] = map_trusted && (ram[0x72] < 7 || (X >= level_x0 && X < level_x1));
            if (!ok[y][i]) continue;
            (void)k;
            int ti = ci * 32 + (my >> 4);
            uint8_t attr = ram[0x2C00 + ti];
            int code = ram[0x2800 + ti] | (attr & 0xC0) << 2;
            if (use_map) {                  /* del mapa de la ROM (o de la caché) */
                uint8_t c8, a8;
                if (margin_tile(x, my, &c8, &a8) < 0) { ok[y][i] = 0; continue; }
                attr = a8;
                code = c8 | (attr & 0xC0) << 2;
            }
            int tx = mx & 15, ty = my & 15;
            if (attr & 0x10) tx = 15 - tx;
            if (attr & 0x20) ty = 15 - ty;
            uint8_t p = tiles[code][ty][tx];
            pen[y][i] = (attr & 7) * 8 + p;
            front[y][i] = (attr & 0x08) && p != 0 && p != 6;
        }
    }
    /* Sprites. La X del hardware tiene 9 bits y el juego la calcula módulo
       512 (rutina f841: X - cámara, AND 0x1FF): un objeto a 256-299 píxeles
       queda con el bit 8 puesto y byte bajo 0-43, que la placa dibuja en
       -256..-213 (fuera de pantalla). Así que la lista de sprites sí tiene
       lo que hay a la derecha: bit 8 y byte bajo pequeño = margen derecho;
       bit 8 y byte bajo grande = margen izquierdo. */
    for (int offs = 0x200 - 4; offs >= 0; offs -= 4) {
        const uint8_t *s = board.sprite_buf + offs;
        uint8_t attr = s[1];
        int code = s[0] | (attr << 2 & 0x300);
        int col = 0x40 + ((attr >> 4) & 3) * 16;
        int px0, py0 = s[2];
        if (!(attr & 1)) px0 = s[3];                    /* 0..255: puede asomar a la derecha */
        else if (s[3] < 128) px0 = s[3] + 0x100;        /* a la derecha de la pantalla */
        else px0 = s[3] - 0x100;                        /* a la izquierda */
        if (px0 + 16 <= x0 || px0 >= x1) continue;
        for (int py = 0; py < 16; py++) {
            int y = py0 + py;
            if (y < 16 || y > 239) continue;
            int ty = (attr & 0x08) ? 15 - py : py;
            for (int px = 0; px < 16; px++) {
                int i = px0 + px - x0;
                if (i < 0 || i >= w || !ok[y][i]) continue;
                int tx = (attr & 0x04) ? 15 - px : px;
                uint8_t p = sprites[code][ty][tx];
                if (p != 15 && !front[y][i]) pen[y][i] = col + p;
            }
        }
    }
    for (int y = 0; y < SCREEN_H; y++)
        for (int i = 0; i < w; i++)
            out[y * WIDE_W + WIDE_MARGIN + x0 + i] = ok[y + 16][i] ? pal[pen[y + 16][i]] : 0;
}

int video_wide_map_ok(void) { return map_trusted; }
void video_wide_stats(int *n, int *bad) { *n = wide_n; *bad = wide_bad | (map_fresh ? 0 : 0x10000); }
#ifdef GNG_WIDE_DEBUG
int video_wide_debug_tile(int x, int y, uint8_t *c, uint8_t *a) {
    int sy = (board.scroll[2] | board.scroll[3] << 8) & 511;
    return map_tile(map_ax + x, ((y + sy) & 511) >> 4, c, a);
}
int video_wide_debug_ax(void) { return map_ax; }
#endif

/* Diamond Run: cada escena cabe entera en el mapa de fondo de 512x512 y el
   juego la mueve con el scroll del hardware, así que los márgenes salen del
   propio mapa (sin dar la vuelta: fuera de la escena, negro). Sprites como
   en render_side (X de 9 bits). */
static void render_side_dr(uint32_t *out, int x0, int x1, const uint32_t *pal) {
    static uint8_t pen[256][WIDE_MARGIN], front[256][WIDE_MARGIN], ok[256][WIDE_MARGIN];
    const uint8_t *ram = board.ram;
    int sx = board.scroll[0] | board.scroll[1] << 8;
    int sy = board.scroll[2] | board.scroll[3] << 8;
    int w = x1 - x0;
    for (int y = 16; y < 240; y++) {
        int my = (y + sy) & 511;
        for (int i = 0; i < w; i++) {
            int mx = x0 + i + (sx & 511);
            ok[y][i] = mx >= 0 && mx < 512;
            if (!ok[y][i]) continue;
            int ti = (mx >> 4) * 32 + (my >> 4);
            uint8_t attr = ram[0x2C00 + ti];
            int code = ram[0x2800 + ti] | (attr & 0xC0) << 2;
            int tx = mx & 15, ty = my & 15;
            if (attr & 0x10) tx = 15 - tx;
            if (attr & 0x20) ty = 15 - ty;
            uint8_t p = tiles[code][ty][tx];
            pen[y][i] = (attr & 7) * 8 + p;
            front[y][i] = (attr & 0x08) && p != 0 && p != 6;
        }
    }
    for (int offs = 0x200 - 4; offs >= 0; offs -= 4) {
        const uint8_t *s = board.sprite_buf + offs;
        uint8_t attr = s[1];
        int code = s[0] | (attr << 2 & 0x300);
        int col = 0x40 + ((attr >> 4) & 3) * 16;
        int px0, py0 = s[2];
        if (!(attr & 1)) px0 = s[3];
        else if (s[3] < 128) px0 = s[3] + 0x100;
        else px0 = s[3] - 0x100;
        if (px0 + 16 <= x0 || px0 >= x1) continue;
        for (int py = 0; py < 16; py++) {
            int y = py0 + py;
            if (y < 16 || y > 239) continue;
            int ty = (attr & 0x08) ? 15 - py : py;
            for (int px = 0; px < 16; px++) {
                int i = px0 + px - x0;
                if (i < 0 || i >= w || !ok[y][i]) continue;
                int tx = (attr & 0x04) ? 15 - px : px;
                uint8_t p = sprites[code][ty][tx];
                if (p != 15 && !front[y][i]) pen[y][i] = col + p;
            }
        }
    }
    for (int y = 0; y < SCREEN_H; y++)
        for (int i = 0; i < w; i++)
            out[y * WIDE_W + WIDE_MARGIN + x0 + i] = ok[y + 16][i] ? pal[pen[y + 16][i]] : 0;
}

void video_render_margins(uint32_t *out, int extend) {
    for (int y = 0; y < SCREEN_H; y++) {
        memset(out + y * WIDE_W, 0, WIDE_MARGIN * sizeof(uint32_t));
        memset(out + y * WIDE_W + WIDE_MARGIN + SCREEN_W, 0, WIDE_MARGIN * sizeof(uint32_t));
    }
    if (board_hw == 1) {
        if (!extend || board.flip) return;
        uint32_t pal[256];
        for (int i = 0; i < 256; i++) pal[i] = palette_rgb(i);
        render_side_dr(out, -WIDE_MARGIN, 0, pal);
        render_side_dr(out, SCREEN_W, SCREEN_W + WIDE_MARGIN, pal);
        return;
    }
    if (!extend || !wide_ok || !map_trusted || board.flip) return;
    uint32_t pal[256];
    for (int i = 0; i < 256; i++) pal[i] = palette_rgb(i);
    render_side(out, -WIDE_MARGIN, 0, pal);
    render_side(out, SCREEN_W, SCREEN_W + WIDE_MARGIN, pal);
}

/* ---- Texto con la fuente de la ROM, en UTF-8 ----
   La ROM solo tiene mayúsculas, números y unos pocos signos. Las letras con
   tilde, diéresis, Ñ o Ç se dibujan con la letra de la ROM y la marca encima
   (o debajo) pintada aquí: como las letras ocupan las 8 filas del carácter,
   la marca va en la fila de texto de arriba, que en el menú siempre está
   libre. ¿ y ¡ son ? y ! girados. Las minúsculas pasan a mayúsculas. */

int video_utf8_next(const char **ps, int *mark) {
    const unsigned char *s = (const unsigned char *)*ps;
    unsigned cp = s[0];
    int len = 1;
    if (cp >= 0xC0 && cp < 0xE0 && (s[1] & 0xC0) == 0x80) {
        cp = ((cp & 0x1F) << 6) | (s[1] & 0x3F);
        len = 2;
        /* Cirílico (U+0400-045F): minúsculas a mayúsculas; las iguales a una
           latina, con esa letra; el resto, código propio (CYR_BASE + índice) */
        if (cp >= 0x400 && cp < 0x460) {
            *ps += len;
            *mark = MARK_NONE;
            if (cp >= 0x430 && cp < 0x450) cp -= 0x20;
            if (cp == 0x451 || cp == 0x401) { *mark = MARK_DIAER; return 'E'; }     /* Ё */
            if (cp < 0x410 || cp >= 0x430) return '?';
            int i = (int)cp - 0x410;
            if (cyr_latin[i]) return cyr_latin[i];
            if (i == CYR_I_SHORT) *mark = MARK_BREVE;
            return CYR_BASE + i;
        }
    }
    else if (cp >= 0xE0 && cp < 0xF0 && (s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80) {
        cp = ((cp & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F);
        len = 3;
        /* flechas: la ROM tiene ^ (flecha arriba); abajo, izquierda y derecha son ^ girada */
        *ps += len;
        *mark = MARK_NONE;
        if (cp == 0x2191) return '^';
        if (cp == 0x2193) { *mark = MARK_INVERT; return '^'; }
        if (cp == 0x2190) { *mark = MARK_ROTL; return '^'; }
        if (cp == 0x2192) { *mark = MARK_ROTR; return '^'; }
        return '?';
    }
    else if (cp >= 0xF0 && (s[1] & 0xC0) == 0x80) { cp = '?'; len = 4; }
    else if (cp >= 0x80) cp = '?';
    *ps += len;
    *mark = MARK_NONE;
    if (cp >= 'a' && cp <= 'z') return (int)(cp - 32);
    if (cp < 0x80) return (int)cp;
    if (cp >= 0xE0 && cp <= 0xFE && cp != 0xF7) cp -= 0x20;      /* minúsculas latinas */
    static const struct { unsigned cp; char base; int mark; } map[] = {
        { 0xC0, 'A', MARK_GRAVE }, { 0xC1, 'A', MARK_ACUTE }, { 0xC2, 'A', MARK_CIRC },
        { 0xC3, 'A', MARK_TILDE }, { 0xC4, 'A', MARK_DIAER }, { 0xC7, 'C', MARK_CEDIL },
        { 0xC8, 'E', MARK_GRAVE }, { 0xC9, 'E', MARK_ACUTE }, { 0xCA, 'E', MARK_CIRC },
        { 0xCB, 'E', MARK_DIAER }, { 0xCC, 'I', MARK_GRAVE }, { 0xCD, 'I', MARK_ACUTE },
        { 0xCE, 'I', MARK_CIRC }, { 0xCF, 'I', MARK_DIAER }, { 0xD1, 'N', MARK_TILDE },
        { 0xD2, 'O', MARK_GRAVE }, { 0xD3, 'O', MARK_ACUTE }, { 0xD4, 'O', MARK_CIRC },
        { 0xD5, 'O', MARK_TILDE }, { 0xD6, 'O', MARK_DIAER }, { 0xD9, 'U', MARK_GRAVE },
        { 0xDA, 'U', MARK_ACUTE }, { 0xDB, 'U', MARK_CIRC }, { 0xDC, 'U', MARK_DIAER },
        { 0xA1, '!', MARK_INVERT }, { 0xBF, '?', MARK_INVERT },
        { 0xAA, 'A', MARK_NONE }, { 0xBA, 'O', MARK_NONE }, { 0xB7, '.', MARK_NONE },
    };
    for (size_t i = 0; i < sizeof map / sizeof map[0]; i++)
        if (map[i].cp == cp) { *mark = map[i].mark; return map[i].base; }
    return '?';
}

int video_text_len(const char *s) {
    int n = 0, m;
    while (*s) { video_utf8_next(&s, &m); n++; }
    return n;
}

/* Marcas: 8 columnas; filas -3 y -2 respecto al carácter (encima, dejando una
   fila de aire) o 8 y 9 (debajo, la cedilla) */
static const char *const mark_px[][2] = {
    [MARK_ACUTE] = { "....##..", "...##..." },
    [MARK_GRAVE] = { "..##....", "...##..." },
    [MARK_CIRC]  = { "...##...", "..#..#.." },
    [MARK_DIAER] = { "..#..#..", "........" },
    [MARK_TILDE] = { "..##..#.", ".#..##.." },
    [MARK_CEDIL] = { "...##...", "..##...." },
    [MARK_BREVE] = { "..#..#..", "...##..." },
};

/* Fuente: la de la ROM si es Ghosts'n Goblins; si no (Diamond Run tiene otras
   letras en esos códigos), la propia del port */
static int own_font;
void video_text_own_font(int on) { own_font = on; }

static int glyph_px(int code, int x, int y) {
    if (code >= CYR_BASE) {                         /* cirílico */
        int i = code - CYR_BASE;
        if (i < 0 || i >= 32) return 0;
        if (own_font) {
            if (y > 6) return 0;
            const uint8_t *g = cyr5[i];
            int c = x - 1;
            int b = c >= 0 && c < 5 && (g[y] & (0x10 >> c));
            int l = c >= 1 && c < 6 && (g[y] & (0x10 >> (c - 1)));
            int r = c + 1 < 5 && c + 1 >= 0 && (g[y] & (0x10 >> (c + 1)));
            return b || (l && !r);      /* negrita sin tapar los huecos (Ш, Ж, Ю) */
        }
        if (cyr_mirror[i]) {            /* la sombra sigue a la derecha */
            if (x >= 7) return 0;
            uint8_t p = chars[(int)cyr_mirror[i]][y][6 - x];
            if (p == 3) return 0;
            if (p != 2) return 1;
            return x > 0 && chars[(int)cyr_mirror[i]][y][7 - x] != 3 ? 2 : 1;
        }
        /* Dibujadas con trazos de 2 píxeles: el último píxel de cada tramo
           horizontal hace de sombra, como el color oscuro de las de la ROM */
        uint8_t row = cyr8[i][y];
        int on = (row >> (7 - x)) & 1;
        if (!on) return 0;
        int left = x > 0 && ((row >> (8 - x)) & 1), right = x < 7 && ((row >> (6 - x)) & 1);
        return left && !right ? 2 : 1;
    }
    if (!own_font) {
        /* Letras de la ROM: el color 2 es la sombra (oscuro en el juego); si
           se pintara del mismo color que el resto, el trazo engordaría */
        uint8_t p = chars[code][y][x];
        return p == 3 ? 0 : p == 2 ? 2 : 1;
    }
    if (code < 0 || code >= 128 || y > 6) return 0;
    const uint8_t *g = menu_font[code];
    int c = x - 1;                                  /* columnas 1-6: negrita */
    int b = c >= 0 && c < 5 && (g[y] & (0x10 >> c));
    int l = c >= 1 && c < 6 && (g[y] & (0x10 >> (c - 1)));
    int r = c + 1 >= 0 && c + 1 < 5 && (g[y] & (0x10 >> (c + 1)));
    return b || (l && !r);          /* sin tapar los huecos entre trazos (M, W) */
}

static void put_px(uint32_t *fb, int x, int y, uint32_t rgb) {
    if (x >= 0 && x < SCREEN_W && y >= 0 && y < SCREEN_H) fb[y * SCREEN_W + x] = rgb;
}

void video_text(uint32_t *fb, int col, int row, const char *s, uint32_t rgb) {
    for (; *s; col++) {
        int mark, code = video_utf8_next(&s, &mark);
        if (col < 0 || col >= 32 || row < 0 || row >= SCREEN_H / 8) continue;
        int x0 = col * 8, y0 = row * 8;
        uint32_t shade = ((rgb >> 2) & 0x3F3F3F) + ((rgb >> 4) & 0x0F0F0F);
        for (int y = 0; y < 8; y++)
            for (int x = 0; x < 8; x++) {
                int p = glyph_px(code, x, y);
                if (!p) continue;
                uint32_t c = p == 2 ? shade : rgb;
                if (mark == MARK_INVERT) put_px(fb, x0 + 7 - x, y0 + 7 - y, c);
                else if (mark == MARK_ROTR) put_px(fb, x0 + 7 - y, y0 + x, c);
                else if (mark == MARK_ROTL) put_px(fb, x0 + y, y0 + 7 - x, c);
                else put_px(fb, x0 + x, y0 + y, c);
            }
        if (mark == MARK_NONE || mark == MARK_INVERT || mark == MARK_ROTL || mark == MARK_ROTR) continue;
        int ytop = mark == MARK_CEDIL ? y0 + 8 : y0 - 3;
        for (int r = 0; r < 2; r++)
            for (int x = 0; x < 8; x++)
                if (mark_px[mark][r][x] == '#') put_px(fb, x0 + x, ytop + r, rgb);
    }
}

/* Lo que recuerda el 16:9 de un frame a otro (scroll acumulado, columnas,
   caché de tiles...). El reproductor de grabaciones lo guarda con cada foto
   de la placa: si no, al rebobinar los márgenes salían mal (este código da por
   hecho que el juego va hacia delante). */
#define WS(x) { &(x), sizeof(x) }
static const struct { void *p; size_t n; } wide_vars[] = {
    WS(world_x), WS(last_sx), WS(col_world), WS(wide_ok), WS(level_x0), WS(level_x1),
    WS(row_adj), WS(map_fresh), WS(wide_n), WS(wide_bad), WS(map_trusted), WS(hold),
    WS(map_ax), WS(dcache), WS(n_anim), WS(anim_from), WS(anim_to), WS(bg_cols_written),
    WS(fill_cam), WS(fill_level), WS(fill_wait), WS(edge_cam),
};

/* Lo de arriba que cambia la partida (no solo la imagen), como al arrancar: para las
   grabaciones viejas, que no lo traen */
void video_wide_reset(void) { fill_cam = fill_level = edge_cam = -1; fill_wait = 0; }

size_t video_wide_state_size(void) {
    size_t n = 0;
    for (size_t i = 0; i < sizeof wide_vars / sizeof wide_vars[0]; i++) n += wide_vars[i].n;
    return n;
}
void video_wide_state_save(uint8_t *p) {
    for (size_t i = 0; i < sizeof wide_vars / sizeof wide_vars[0]; i++) {
        memcpy(p, wide_vars[i].p, wide_vars[i].n);
        p += wide_vars[i].n;
    }
}
size_t video_wide_state_cut(void) { return sizeof edge_cam; }
void video_wide_state_load(const uint8_t *p, int old) {
    edge_cam = -1;
    for (size_t i = 0; i < sizeof wide_vars / sizeof wide_vars[0] - (old ? 1 : 0); i++) {
        memcpy(wide_vars[i].p, p, wide_vars[i].n);
        p += wide_vars[i].n;
    }
    if (n_anim < 0 || n_anim > MAX_ANIM) n_anim = 0;     /* (puede venir de un fichero estropeado) */
}
