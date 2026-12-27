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

#include "sound.h"
#include "video.h"

uint32_t bg_cols_written;      /* bit c: columna c del fondo escrita en este frame */

void (*cpu_run)(int32_t budget);
int cpu_stop;

cpu_t c;
int32_t cycles;
int irq_line;
uint16_t dbg_pc;

board_t board;

static uint8_t *rom;            /* región 'maincpu' de 0x18000 bytes */
static int log_sound;           /* GNG_LOG_SOUND: anotar los comandos de sonido */

int current_bank(void) { return board.bank; }

void fatal(const char *msg, uint16_t pc) {
    fprintf(stderr, "\n*** %s at %04x (bank %d, last instruction %04x, frame %u)\n",
            msg, pc, board.bank, dbg_pc, board.frame);
    fprintf(stderr, "    A=%02x B=%02x X=%04x Y=%04x U=%04x S=%04x DP=%02x CC=%02x\n",
            c.a, c.b, c.x, c.y, c.u, c.s, c.dp, c.cc);
    exit(1);
}

const uint8_t *board_rom(void) { return rom; }

static const uint8_t *bank_ptr(void) {
    if (board.bank == 4) return rom + 0x4000;             /* gg4, primera mitad */
    return rom + 0x10000 + (board.bank & 3) * 0x2000;     /* gg5, páginas 0-3 */
}

#ifdef GNG_WRLOG
void (*rd_log)(uint16_t a);              /* solo en pruebas: ver cada lectura */
#endif
int board_hw;

uint8_t RD8(uint16_t a) {
#ifdef GNG_WRLOG
    if (rd_log) rd_log(a);
#endif
    if (a < 0x3000) return board.ram[a];
    if (a >= 0x6000) {
        /* Diamond Run escribe en 6048 y lee 6000 esperando 0, no lo que hay
           en la ROM (protección; según el driver de MAME) */
        if (a == 0x6000 && board_hw == 1) return 0;
        return rom[a];
    }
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
    if (board_hw == 1 && a < 0x3400) return 0;      /* Diamond Run: 3005-33ff a 0, como en MAME */
    return 0xFF;
}

#ifdef GNG_WRLOG
void (*wr_log)(uint16_t a, uint8_t v);   /* solo en pruebas: ver cada escritura */
#endif
void WR8(uint16_t a, uint8_t v) {
#ifdef GNG_WRLOG
    if (wr_log) wr_log(a, v);
#endif
    if (a < 0x3000) {
        board.ram[a] = v;
        /* columnas del fondo que el juego redibuja (para el modo 16:9) */
        if (a >= 0x2800) bg_cols_written |= 1u << (((a - 0x2800) & 0x3FF) >> 5);
        return;
    }
    if (a >= 0x3800 && a < 0x3A00) { board.palette[a - 0x3800] = v; return; }
    switch (a) {
    case 0x3A00:
        board.sound_latch = v;
        board.sound_writes++;
        if (log_sound) fprintf(stderr, "frame %5u: sound command %02x\n", board.frame, v);
        return;
    case 0x3B08: board.scroll[0] = v; return;
    case 0x3B09: board.scroll[1] = v; return;
    case 0x3B0A: board.scroll[2] = v; return;
    case 0x3B0B: board.scroll[3] = v; return;
    case 0x3C00: return;                                    /* watchdog */
    case 0x3D00:                                        /* 1 = normal, 0 = girada */
        if (board_hw == 0) board.flip = !(v & 1);       /* Diamond Run no tiene ese circuito */
        return;
    case 0x3E00: board.bank = (v == 4) ? 4 : (v & 3); return;   /* como gng.cpp */
    }
    /* 3d01-3d07 (contadores de monedas, etc.) y escrituras en ROM: se ignoran */
}

void board_init(uint8_t *maincpu, const uint8_t *audiocpu) {
    rom = maincpu;
    log_sound = getenv("GNG_LOG_SOUND") != NULL;
    if (irq_delay < 0) { const char *e = getenv("GNG_IRQ_DELAY"); irq_delay = e ? atoi(e) : 99; }
    memset(&board, 0, sizeof board);
    memset(&c, 0, sizeof c);
    /* Entradas activas a nivel bajo: 0xFF = nada pulsado */
    board.in_system = board.in_p1 = board.in_p2 = 0xFF;
    /* DIP switches por defecto (los mismos que MAME): 1 moneda 1 partida,
       sonido en la demo, mueble vertical, 3 vidas, dificultad normal */
    board.dsw1 = 0xDF;
    board.dsw2 = 0xFB;
    if (board_hw == 1) {        /* Diamond Run: los suyos (3 vidas, pérdida de energía normal) */
        board.dsw1 = 0x81;
        board.dsw2 = 0x07;
    }
    c.cc = CC_I | CC_F;
    c.pc = RD16(0xFFFE);
    sound_init(audiocpu);
}

/* Momento del vblank (y de la IRQ) dentro de nuestro frame, en ciclos desde
   su principio. Con 99 la RAM entera (pila incluida) coincide byte a byte con
   MAME frame a frame; con 98 o 100 ya no. GNG_IRQ_DELAY permite probar otros. */
int irq_delay = -1;
/* Ciclos del 6809 por frame. Con el procesador "rápido" (menú) se dobla: el
   juego nunca se queda sin tiempo y desaparecen las ralentizaciones de la
   placa original. */
int32_t cpu_cycles_frame = CYCLES_PER_FRAME;
void (*vblank_hook)(void);

static void vblank(void) {
    /* vblank: la placa copia la RAM de sprites a su búfer y pide la IRQ */
    memcpy(board.sprite_buf, board.ram + 0x1E00, 0x200);
    irq_line = 1;
    if (vblank_hook) vblank_hook();
}

extern int wide_objects, wide_edges;
void board_frame(void) {
    if (wide_objects && (wide_fix || wide_edges > 1)) video_wide_fill();
    if (wide_objects && wide_edges) video_edge_fill();
    /* El 6809 y el Z80 avanzan en 4 trozos; al principio de cada uno el Z80
       recibe su IRQ periódica (4 por frame, como en la placa) */
    for (int i = 0; i < 4; i++) {
        if (i == 0 && irq_delay > 0) {
            cpu_run(irq_delay);
            vblank();
            cpu_run(cpu_cycles_frame / 4 - irq_delay);
        } else {
            cpu_run(cpu_cycles_frame / 4);
        }
        sound_irq();
        sound_run(Z80_CYCLES_PER_FRAME / 4);
    }
    if (irq_delay <= 0) vblank();
    if (wide_objects && wide_edges > 3) video_map_fix();
    board.frame++;
    video_wide_track();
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
