#ifndef GNG_RUNTIME_H
#define GNG_RUNTIME_H

#include <stdint.h>

/* 6 MHz de reloj de píxel, 384 x 262 por frame -> 59,64 Hz.
   El 6809 va a 1,5 MHz: 1500000 / 59,637 = 25152 ciclos por frame. */
#define CYCLES_PER_FRAME 25152

typedef struct {
    uint8_t ram[0x3000];        /* 0000-2fff: RAM, sprites y RAM de vídeo */
    uint8_t palette[0x200];     /* 3800-39ff */
    uint8_t sprite_buf[0x200];  /* copia de 1e00-1fff hecha en el vblank */
    uint8_t scroll[4];          /* 3b08-3b0b */
    uint8_t in_system, in_p1, in_p2, dsw1, dsw2;
    uint8_t sound_latch;
    uint32_t sound_writes;
    int bank, flip;
    uint32_t frame;
} board_t;

extern board_t board;

void board_init(uint8_t *maincpu, const uint8_t *audiocpu);
extern int board_hw;                /* HW_GNG o HW_DIAMRUN (version.h); lo pone version_select */
void board_frame(void);
int board_dump_frame(const char *path);

/* Código recompilado de la versión elegida (src/version.c) */
extern void (*cpu_run)(int32_t budget);
extern int32_t cpu_cycles_frame;      /* CYCLES_PER_FRAME, o el doble en modo rápido */
const uint8_t *board_rom(void);      /* región maincpu (0x18000 bytes) */
extern int irq_delay;               /* ciclos del frame hasta el vblank (99; GNG_IRQ_DELAY) */
extern void (*vblank_hook)(void);   /* para --ciclos: se llama al pedir la IRQ */

#endif
