/*
 * video.c - El chip de vídeo de la placa, en C.
 * Traducción directa de tools/render_frame.py (validado contra MAME).
 *
 * Orden de dibujo: fondo con scroll -> sprites -> parte delantera del fondo
 * (tapa a los sprites) -> capa de texto.
 */
#include <stdio.h>
#include <string.h>

#include "runtime.h"
#include "video.h"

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
    for (int y = 0; y < SCREEN_H; y++)
        for (int x = 0; x < SCREEN_W; x++)
            fb[y * SCREEN_W + x] = pal[pen[y + 16][x]];
}
