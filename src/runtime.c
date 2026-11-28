/*
 * runtime.c - La "placa" de Ghosts'n Goblins para el código recompilado:
 * mapa de memoria, bancos de ROM, entradas, registros de vídeo y la
 * interrupción de cada frame. Basado en el driver de MAME (gng.cpp).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cpu.h"
#include "runtime.h"

cpu_t c;
int32_t cycles;
int irq_line;
uint16_t dbg_pc;

board_t board;

static uint8_t *rom;            /* región 'maincpu' de 0x18000 bytes */

int current_bank(void) { return board.bank; }

void fatal(const char *msg, uint16_t pc) {
    fprintf(stderr, "\n*** %s en %04x (banco %d, última instrucción %04x, frame %u)\n",
            msg, pc, board.bank, dbg_pc, board.frame);
    fprintf(stderr, "    A=%02x B=%02x X=%04x Y=%04x U=%04x S=%04x DP=%02x CC=%02x\n",
            c.a, c.b, c.x, c.y, c.u, c.s, c.dp, c.cc);
    exit(1);
}

static const uint8_t *bank_ptr(void) {
    if (board.bank == 4) return rom + 0x4000;             /* gg4, primera mitad */
    return rom + 0x10000 + (board.bank & 3) * 0x2000;     /* gg5, páginas 0-3 */
}

uint8_t RD8(uint16_t a) {
    if (a < 0x3000) return board.ram[a];
    if (a >= 0x6000) return rom[a];
    if (a >= 0x4000) return bank_ptr()[a - 0x4000];
    switch (a) {
    case 0x3000: return board.in_system;
    case 0x3001: return board.in_p1;
    case 0x3002: return board.in_p2;
    case 0x3003: return board.dsw1;
    case 0x3004: return board.dsw2;
    case 0x3C00: return 0xFF;                               /* watchdog */
    }
    if (a >= 0x3800 && a < 0x3A00) return board.palette[a - 0x3800];
    return 0xFF;
}

void WR8(uint16_t a, uint8_t v) {
    if (a < 0x3000) { board.ram[a] = v; return; }
    if (a >= 0x3800 && a < 0x3A00) { board.palette[a - 0x3800] = v; return; }
    switch (a) {
    case 0x3A00: board.sound_latch = v; board.sound_writes++; return;
    case 0x3B08: board.scroll[0] = v; return;
    case 0x3B09: board.scroll[1] = v; return;
    case 0x3B0A: board.scroll[2] = v; return;
    case 0x3B0B: board.scroll[3] = v; return;
    case 0x3C00: return;                                    /* watchdog */
    case 0x3D00: board.flip = v & 1; return;
    case 0x3E00: board.bank = (v == 4) ? 4 : (v & 3); return;   /* como gng.cpp */
    }
    /* 3d01-3d07 (contadores de monedas, etc.) y escrituras en ROM: se ignoran */
}

void board_init(uint8_t *maincpu) {
    rom = maincpu;
    memset(&board, 0, sizeof board);
    memset(&c, 0, sizeof c);
    /* Entradas activas a nivel bajo: 0xFF = nada pulsado */
    board.in_system = board.in_p1 = board.in_p2 = 0xFF;
    board.dsw1 = 0xFF;
    board.dsw2 = 0xFF;
    c.cc = CC_I | CC_F;
    c.pc = RD16(0xFFFE);
}

void board_frame(void) {
    cpu_run(CYCLES_PER_FRAME);
    /* vblank: la placa copia la RAM de sprites a su búfer y pide la IRQ */
    memcpy(board.sprite_buf, board.ram + 0x1E00, 0x200);
    irq_line = 1;
    board.frame++;
}

int board_dump_frame(const char *path) {
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    uint8_t ram[0x3000];
    memcpy(ram, board.ram, sizeof ram);
    memcpy(ram + 0x1E00, board.sprite_buf, 0x200);
    fwrite("GNGF", 1, 4, f);
    fputc(2, f);
    /* Mismo orden que mame/dump_frame.lua: primero 3900-39ff (BBBBxxxx),
       luego 3800-38ff (RRRRGGGG) */
    fwrite(board.palette + 0x100, 1, 0x100, f);
    fwrite(board.palette, 1, 0x100, f);
    fwrite(board.scroll, 1, 4, f);
    fwrite(ram, 1, sizeof ram, f);
    fclose(f);
    return 0;
}
