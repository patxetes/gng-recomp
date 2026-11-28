/*
 * main_headless.c - Ejecuta el juego recompilado sin pantalla ni sonido.
 *
 *   build/gng_headless N salida.bin [N2 salida2.bin ...]
 *
 * Ejecuta frames y, al llegar al frame N, guarda una captura en el mismo
 * formato que mame/dump_frame.lua, para dibujarla con tools/render_frame.py.
 */
#include <stdio.h>
#include <stdlib.h>

#include "cpu.h"
#include "runtime.h"

static uint8_t maincpu[0x18000];

int main(int argc, char **argv) {
    if (argc < 3 || argc % 2 == 0) {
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
    for (int i = 1; i < argc; i += 2) {
        unsigned target = (unsigned)atoi(argv[i]);
        while (board.frame < target) board_frame();
        board_dump_frame(argv[i + 1]);
        printf("frame %u -> %s (pc=%04x, banco %d, %u bytes al sonido)\n",
               board.frame, argv[i + 1], c.pc, board.bank, board.sound_writes);
    }
    return 0;
}
