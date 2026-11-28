/*
 * main_headless.c - Ejecuta el juego recompilado sin pantalla ni sonido.
 *
 *   build/gng_headless N salida.bin [N2 salida2.bin ...]
 *   build/gng_headless --film HASTA CADA carpeta
 *
 * El modo --film guarda una captura cada CADA frames hasta el frame HASTA
 * (carpeta/f00000.bin, ...); tools/film.py las convierte en un GIF animado.
 *
 * Ejecuta frames y, al llegar al frame N, guarda una captura en el mismo
 * formato que mame/dump_frame.lua, para dibujarla con tools/render_frame.py.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cpu.h"
#include "runtime.h"

static uint8_t maincpu[0x18000];

int main(int argc, char **argv) {
    int film = argc == 5 && strcmp(argv[1], "--film") == 0;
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
        while (board.frame < until) {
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
