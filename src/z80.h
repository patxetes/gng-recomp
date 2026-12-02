#ifndef GNG_Z80_H
#define GNG_Z80_H

#include <stdint.h>

typedef struct {
    uint8_t a, f, b, c, d, e, h, l;
    uint8_t a2, f2, b2, c2, d2, e2, h2, l2;   /* registros alternativos */
    uint16_t ix, iy, sp, pc;
    uint8_t i, r, iff1, iff2, im, halted;
    uint8_t ei_delay;       /* EI no habilita hasta después de la siguiente instrucción */
    int irq_line;           /* línea INT activa */
    int64_t cycles;         /* ciclos ejecutados en total */
} z80_t;

/* Las pone quien usa el Z80 (sound.c) */
uint8_t z80_read(uint16_t a);
void z80_write(uint16_t a, uint8_t v);
uint8_t z80_in(uint16_t port);
void z80_out(uint16_t port, uint8_t v);

void z80_reset(z80_t *z);
int z80_step(z80_t *z);     /* ejecuta una instrucción (o atiende una IRQ); devuelve ciclos */

#endif
