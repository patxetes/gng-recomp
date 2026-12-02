/*
 * loading.c - Pantalla de carga: mientras la placa hace su test de arranque
 * (la pantalla está en negro unos 6 s) o mientras arranca otra versión para
 * seguir la partida. Texto con la fuente de la ROM, una barra de progreso y,
 * si el usuario ha puesto una imagen, de fondo.
 */
#include <stdio.h>
#include <string.h>

#include "loading.h"
#include "video.h"
#include "config.h"
#include "lang.h"
#include "png.h"

/* Fondo personalizado: ~/.config/gng-recomp/pantalla_carga.png, escalado
   para que quepa entero (en 16:9 ocupa también los márgenes) */
static int loading_on;                          /* este frame es la pantalla de carga */
static uint32_t *load_img;
static int load_w, load_h, load_tried;
static uint32_t load_bg[WIDE_W * SCREEN_H];
static int load_bg_w;                           /* ancho para el que está hecho load_bg */

static void build_loading_bg(int tw) {
    memset(load_bg, 0, sizeof load_bg);
    load_bg_w = tw;
    /* encajar manteniendo la proporción (los píxeles de la recreativa son
       algo más anchos que altos: 256x224 se ve como 4:3) */
    double px = 4.0 / 3.0 * SCREEN_H / SCREEN_W;    /* ancho de un píxel en pantalla */
    double sx = (double)tw * px / load_w, sy = (double)SCREEN_H / load_h;
    double s = sx < sy ? sx : sy;
    int dw = (int)(load_w * s / px + 0.5), dh = (int)(load_h * s + 0.5);
    if (dw > tw) dw = tw;
    if (dh > SCREEN_H) dh = SCREEN_H;
    int ox = (tw - dw) / 2, oy = (SCREEN_H - dh) / 2;
    for (int y = 0; y < dh; y++) {
        int y0 = y * load_h / dh, y1 = (y + 1) * load_h / dh;
        if (y1 <= y0) y1 = y0 + 1;
        for (int x = 0; x < dw; x++) {
            int x0 = x * load_w / dw, x1 = (x + 1) * load_w / dw;
            if (x1 <= x0) x1 = x0 + 1;
            unsigned r = 0, g = 0, b = 0, n = 0;     /* media de los píxeles que caen aquí */
            for (int yy = y0; yy < y1; yy++)
                for (int xx = x0; xx < x1; xx++) {
                    uint32_t c = load_img[yy * load_w + xx];
                    r += c >> 16 & 255; g += c >> 8 & 255; b += c & 255; n++;
                }
            load_bg[(oy + y) * tw + ox + x] = (r / n) << 16 | (g / n) << 8 | (b / n);
        }
    }
    /* franja oscurecida abajo, detrás del texto y la barra */
    for (int y = 168; y < SCREEN_H; y++)
        for (int x = 0; x < tw; x++) load_bg[y * tw + x] = (load_bg[y * tw + x] >> 2) & 0x3F3F3F;
}

static const uint32_t *loading_bg(int wide) {
    if (!load_tried) {
        load_tried = 1;
        char p[600];
        snprintf(p, sizeof p, "%s/pantalla_carga.png", config_dir());
        load_img = png_load(p, &load_w, &load_h);
        if (load_img) printf("Pantalla de carga: %s (%dx%d)\n", p, load_w, load_h);
    }
    if (!load_img) return NULL;
    int tw = wide ? WIDE_W : SCREEN_W;
    if (load_bg_w != tw) build_loading_bg(tw);
    return load_bg;
}

void loading_draw(uint32_t *out, const char *line, int progress, unsigned ticks, int wide) {
    loading_on = 1;
    const uint32_t *bg = loading_bg(wide);
    if (bg) {
        int off = (load_bg_w - SCREEN_W) / 2;
        for (int y = 0; y < SCREEN_H; y++)
            memcpy(out + y * SCREEN_W, bg + y * load_bg_w + off, SCREEN_W * sizeof(uint32_t));
    } else memset(out, 0, SCREEN_W * SCREEN_H * sizeof(uint32_t));
    /* "CARGANDO" centrado sin los puntos, para que no baile al animarlos */
    char dots[64];
    const char *word = tr(TXT_LOADING);
    snprintf(dots, sizeof dots, "%s%.*s", word, (int)(ticks / 400 % 4), "...");
    video_text(out, (32 - video_text_len(word) - 3) / 2, 22, dots, 0xF0F0F0);
    video_text(out, (32 - video_text_len(line)) / 2, 24, line, 0xF0C020);
    const int bx = 64, by = 208, bw = 128, bh = 6;
    for (int x = bx - 1; x <= bx + bw; x++) out[(by - 1) * SCREEN_W + x] = out[(by + bh) * SCREEN_W + x] = 0x707070;
    for (int y = by - 1; y <= by + bh; y++) out[y * SCREEN_W + bx - 1] = out[y * SCREEN_W + bx + bw] = 0x707070;
    int fill = bw * (progress < 0 ? 0 : progress > 100 ? 100 : progress) / 100;
    for (int y = by + 1; y < by + bh - 1; y++)
        for (int x = bx + 1; x < bx + 1 + fill && x < bx + bw - 1; x++) out[y * SCREEN_W + x] = 0xC03020;
}

void loading_off(void) { loading_on = 0; }

void loading_margins(uint32_t *fb_wide) {
    if (loading_on && load_img && load_bg_w == WIDE_W)
        for (int y = 0; y < SCREEN_H; y++)
            memcpy(fb_wide + y * WIDE_W, load_bg + y * WIDE_W, WIDE_W * sizeof(uint32_t));
}
