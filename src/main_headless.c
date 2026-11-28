/*
 * main_headless.c - Ejecuta el juego recompilado sin pantalla ni sonido.
 *
 *   build/gng_headless N salida.bin [N2 salida2.bin ...]
 *   build/gng_headless --film HASTA CADA carpeta [guion.txt]
 *   build/gng_headless --render captura.bin salida.ppm   (prueba de src/video.c)
 *
 * El modo --film guarda una captura cada CADA frames hasta el frame HASTA
 * (carpeta/f00000.bin, ...); tools/film.py las convierte en un GIF animado.
 *
 * El guion (opcional) simula pulsaciones, una por línea:
 *     DESDE HASTA TECLAS        p. ej.   1000 1010 c   (moneda)
 * Teclas: c moneda, s empezar, r l u d direcciones, f disparar, j saltar.
 * Líneas que empiezan por # se ignoran.
 *
 * Ejecuta frames y, al llegar al frame N, guarda una captura en el mismo
 * formato que mame/dump_frame.lua, para dibujarla con tools/render_frame.py.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cpu.h"
#include "runtime.h"
#include "video.h"

static uint8_t maincpu[0x18000];

typedef struct { unsigned from, to; char keys[16]; } press_t;
static press_t script[512];
static int nscript;

static void load_script(const char *path) {
    FILE *f = fopen(path, "r");
    char line[128];
    if (!f) { fprintf(stderr, "No encuentro el guion %s\n", path); exit(1); }
    while (fgets(line, sizeof line, f) && nscript < 512) {
        press_t *p = &script[nscript];
        if (line[0] == '#') continue;
        if (sscanf(line, "%u %u %15s", &p->from, &p->to, p->keys) == 3) nscript++;
    }
    fclose(f);
}

static void apply_script(unsigned frame) {
    uint8_t p1 = 0, sys = 0;
    for (int i = 0; i < nscript; i++) {
        if (frame < script[i].from || frame > script[i].to) continue;
        for (const char *k = script[i].keys; *k; k++)
            switch (*k) {
            case 'c': sys |= 0x40; break;  case 's': sys |= 0x01; break;
            case 'r': p1 |= 0x01; break;   case 'l': p1 |= 0x02; break;
            case 'd': p1 |= 0x04; break;   case 'u': p1 |= 0x08; break;
            case 'f': p1 |= 0x10; break;   case 'j': p1 |= 0x20; break;
            }
    }
    board.in_p1 = (uint8_t)~p1;
    board.in_system = (uint8_t)~sys;
}

int main(int argc, char **argv) {
    if (argc == 4 && strcmp(argv[1], "--render") == 0) {
        /* Carga una captura (de MAME o nuestra) y la dibuja con src/video.c */
        static uint8_t d[5 + 0x200 + 4 + 0x3000];
        static uint32_t fb[SCREEN_W * SCREEN_H];
        FILE *in = fopen(argv[2], "rb");
        if (!in || fread(d, 1, sizeof d, in) != sizeof d || d[4] != 2) { fprintf(stderr, "captura no válida\n"); return 1; }
        fclose(in);
        if (video_init("build/gfx.bin")) { fprintf(stderr, "falta build/gfx.bin\n"); return 1; }
        memcpy(board.palette + 0x100, d + 5, 0x100);      /* 3900-39ff */
        memcpy(board.palette, d + 5 + 0x100, 0x100);      /* 3800-38ff */
        memcpy(board.scroll, d + 5 + 0x200, 4);
        memcpy(board.ram, d + 5 + 0x200 + 4, 0x3000);
        memcpy(board.sprite_buf, board.ram + 0x1E00, 0x200);
        video_render(fb);
        FILE *o = fopen(argv[3], "wb");
        fprintf(o, "P6 %d %d 255\n", SCREEN_W, SCREEN_H);
        for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
            fputc(fb[i] >> 16, o); fputc(fb[i] >> 8 & 255, o); fputc(fb[i] & 255, o);
        }
        fclose(o);
        return 0;
    }
    int film = (argc == 5 || argc == 6) && strcmp(argv[1], "--film") == 0;
    if (!film && (argc < 3 || argc % 2 == 0)) {
        fprintf(stderr, "uso: %s FRAME salida.bin [FRAME salida.bin ...]\n", argv[0]);
        return 1;
    }
    FILE *f = fopen("build/maincpu.bin", "rb");
    if (!f || fread(maincpu, 1, sizeof maincpu, f) != sizeof maincpu) {
        fprintf(stderr, "No encuentro build/maincpu.bin (ejecuta 'make' desde la raíz)\n");
        return 1;
    }
    fclose(f);

    board_init(maincpu);
    if (film) {
        unsigned until = (unsigned)atoi(argv[2]), every = (unsigned)atoi(argv[3]);
        char path[512];
        if (!every) every = 1;
        if (argc == 6) load_script(argv[5]);
        while (board.frame < until) {
            apply_script(board.frame);
            board_frame();
            if (board.frame % every == 0) {
                snprintf(path, sizeof path, "%s/f%05u.bin", argv[4], board.frame);
                if (board_dump_frame(path)) { fprintf(stderr, "No puedo escribir %s\n", path); return 1; }
            }
        }
        printf("%u capturas en %s/\n", until / every, argv[4]);
        return 0;
    }
    for (int i = 1; i < argc; i += 2) {
        unsigned target = (unsigned)atoi(argv[i]);
        while (board.frame < target) board_frame();
        board_dump_frame(argv[i + 1]);
        printf("frame %u -> %s (pc=%04x, banco %d, %u bytes al sonido)\n",
               board.frame, argv[i + 1], c.pc, board.bank, board.sound_writes);
    }
    return 0;
}
