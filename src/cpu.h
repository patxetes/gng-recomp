/*
 * cpu.h - Estado del 6809 y operaciones de la ALU para el código recompilado.
 *
 * El código generado (build/gng_code.c) traduce cada instrucción del juego a
 * unas líneas de C que usan estas funciones. Los flags (CC) se calculan igual
 * que en el chip real, porque el juego toma decisiones con ellos.
 */
#ifndef GNG_CPU_H
#define GNG_CPU_H

#include <stdint.h>

/* Bits del registro de condición CC */
#define CC_E 0x80   /* se apilaron todos los registros (para RTI) */
#define CC_F 0x40   /* máscara FIRQ */
#define CC_H 0x20   /* medio acarreo (para DAA) */
#define CC_I 0x10   /* máscara IRQ */
#define CC_N 0x08
#define CC_Z 0x04
#define CC_V 0x02
#define CC_C 0x01

typedef struct {
    uint8_t a, b, dp, cc;
    uint16_t x, y, u, s, pc;
} cpu_t;

extern cpu_t c;
extern int32_t cycles;        /* ciclos que quedan en este trozo de ejecución */
extern int irq_line;          /* línea IRQ activa (la pone el vblank) */
extern uint16_t dbg_pc;       /* última instrucción iniciada (para depurar) */
extern int cpu_stop;          /* el código generado lo pone a 1 al agotar el frame */

/* Memoria (runtime.c) */
uint8_t RD8(uint16_t a);
void WR8(uint16_t a, uint8_t v);
int current_bank(void);
void fatal(const char *msg, uint16_t pc);
int gng_hook(int id);   /* ganchos del código generado (src/debug.c) */

static inline uint16_t RD16(uint16_t a) { return (uint16_t)(RD8(a) << 8 | RD8((uint16_t)(a + 1))); }
static inline void WR16(uint16_t a, uint16_t v) { WR8(a, v >> 8); WR8((uint16_t)(a + 1), v & 0xFF); }

#define D ((uint16_t)((c.a << 8) | c.b))
#define SET_D(v) do { uint16_t _v = (v); c.a = _v >> 8; c.b = _v & 0xFF; } while (0)

/* ---- flags ---- */
static inline void nz8(uint8_t v) {
    c.cc &= ~(CC_N | CC_Z);
    if (v & 0x80) c.cc |= CC_N;
    if (!v) c.cc |= CC_Z;
}
static inline void nz16(uint16_t v) {
    c.cc &= ~(CC_N | CC_Z);
    if (v & 0x8000) c.cc |= CC_N;
    if (!v) c.cc |= CC_Z;
}
/* LD, ST, AND, OR, EOR, BIT, TST: N y Z según el valor, V = 0 */
static inline void logic8(uint8_t v) { nz8(v); c.cc &= ~CC_V; }
static inline void logic16(uint16_t v) { nz16(v); c.cc &= ~CC_V; }

static inline uint8_t add8(uint8_t a, uint8_t b, int carry) {
    unsigned r = a + b + carry;
    uint8_t r8 = (uint8_t)r;
    c.cc &= ~(CC_H | CC_N | CC_Z | CC_V | CC_C);
    if ((a ^ b ^ r) & 0x10) c.cc |= CC_H;
    if (r8 & 0x80) c.cc |= CC_N;
    if (!r8) c.cc |= CC_Z;
    if ((~(a ^ b) & (a ^ r)) & 0x80) c.cc |= CC_V;
    if (r & 0x100) c.cc |= CC_C;
    return r8;
}
static inline uint8_t sub8(uint8_t a, uint8_t b, int borrow) {
    unsigned r = a - b - borrow;
    uint8_t r8 = (uint8_t)r;
    c.cc &= ~(CC_N | CC_Z | CC_V | CC_C);
    if (r8 & 0x80) c.cc |= CC_N;
    if (!r8) c.cc |= CC_Z;
    if (((a ^ b) & (a ^ r)) & 0x80) c.cc |= CC_V;
    if (r & 0x100) c.cc |= CC_C;
    return r8;
}
static inline uint16_t add16(uint16_t a, uint16_t b) {
    uint32_t r = (uint32_t)a + b;
    uint16_t r16 = (uint16_t)r;
    c.cc &= ~(CC_N | CC_Z | CC_V | CC_C);
    if (r16 & 0x8000) c.cc |= CC_N;
    if (!r16) c.cc |= CC_Z;
    if ((~(a ^ b) & (a ^ r)) & 0x8000) c.cc |= CC_V;
    if (r & 0x10000) c.cc |= CC_C;
    return r16;
}
static inline uint16_t sub16(uint16_t a, uint16_t b) {
    uint32_t r = (uint32_t)a - b;
    uint16_t r16 = (uint16_t)r;
    c.cc &= ~(CC_N | CC_Z | CC_V | CC_C);
    if (r16 & 0x8000) c.cc |= CC_N;
    if (!r16) c.cc |= CC_Z;
    if (((a ^ b) & (a ^ r)) & 0x8000) c.cc |= CC_V;
    if (r & 0x10000) c.cc |= CC_C;
    return r16;
}

/* ---- lectura-modificación-escritura ---- */
static inline uint8_t op_neg(uint8_t m) {
    uint8_t r = sub8(0, m, 0);
    return r;
}
static inline uint8_t op_com(uint8_t m) {
    uint8_t r = (uint8_t)~m;
    logic8(r); c.cc |= CC_C;
    return r;
}
static inline uint8_t op_lsr(uint8_t m) {
    c.cc &= ~(CC_N | CC_Z | CC_C);
    if (m & 1) c.cc |= CC_C;
    uint8_t r = m >> 1;
    if (!r) c.cc |= CC_Z;
    return r;
}
static inline uint8_t op_ror(uint8_t m) {
    uint8_t r = (uint8_t)((m >> 1) | ((c.cc & CC_C) ? 0x80 : 0));
    c.cc &= ~CC_C;
    if (m & 1) c.cc |= CC_C;
    nz8(r);
    return r;
}
static inline uint8_t op_asr(uint8_t m) {
    uint8_t r = (uint8_t)((m >> 1) | (m & 0x80));
    c.cc &= ~CC_C;
    if (m & 1) c.cc |= CC_C;
    nz8(r);
    return r;
}
static inline uint8_t op_asl(uint8_t m) {
    uint8_t r = (uint8_t)(m << 1);
    c.cc &= ~(CC_V | CC_C);
    if (m & 0x80) c.cc |= CC_C;
    if ((m ^ (m << 1)) & 0x80) c.cc |= CC_V;
    nz8(r);
    return r;
}
static inline uint8_t op_rol(uint8_t m) {
    uint8_t r = (uint8_t)((m << 1) | ((c.cc & CC_C) ? 1 : 0));
    c.cc &= ~(CC_V | CC_C);
    if (m & 0x80) c.cc |= CC_C;
    if ((m ^ (m << 1)) & 0x80) c.cc |= CC_V;
    nz8(r);
    return r;
}
static inline uint8_t op_dec(uint8_t m) {
    uint8_t r = (uint8_t)(m - 1);
    c.cc &= ~CC_V;
    if (m == 0x80) c.cc |= CC_V;
    nz8(r);
    return r;
}
static inline uint8_t op_inc(uint8_t m) {
    uint8_t r = (uint8_t)(m + 1);
    c.cc &= ~CC_V;
    if (m == 0x7F) c.cc |= CC_V;
    nz8(r);
    return r;
}
static inline uint8_t op_tst(uint8_t m) { logic8(m); return m; }
static inline uint8_t op_clr(uint8_t m) {
    (void)m;
    c.cc &= ~(CC_N | CC_V | CC_C);
    c.cc |= CC_Z;
    return 0;
}

static inline void op_daa(void) {
    uint8_t a = c.a, cf = 0;
    uint8_t lsn = a & 0x0F, msn = a & 0xF0;
    if ((c.cc & CC_H) || lsn > 9) cf |= 0x06;
    if ((c.cc & CC_C) || msn > 0x90 || (msn > 0x80 && lsn > 9)) cf |= 0x60;
    unsigned t = a + cf;
    c.a = (uint8_t)t;
    nz8(c.a);
    c.cc &= ~CC_V;
    if (t & 0x100) c.cc |= CC_C;
}
static inline void op_mul(void) {
    uint16_t r = (uint16_t)(c.a * c.b);
    SET_D(r);
    c.cc &= ~(CC_Z | CC_C);
    if (!r) c.cc |= CC_Z;
    if (r & 0x80) c.cc |= CC_C;
}
static inline void op_sex(void) {
    c.a = (c.b & 0x80) ? 0xFF : 0x00;
    nz16(D);
}

/* ---- pila ---- */
static inline void push8(uint16_t *sp, uint8_t v) { (*sp)--; WR8(*sp, v); }
static inline void push16(uint16_t *sp, uint16_t v) { push8(sp, v & 0xFF); push8(sp, v >> 8); }
static inline uint8_t pull8(uint16_t *sp) { uint8_t v = RD8(*sp); (*sp)++; return v; }
static inline uint16_t pull16(uint16_t *sp) { uint16_t h = pull8(sp); return (uint16_t)(h << 8 | pull8(sp)); }

/* PSHS/PSHU: 'other' es el otro puntero de pila (U para PSHS, S para PSHU) */
static inline void op_psh(uint16_t *sp, uint16_t other, uint8_t m, uint16_t pc) {
    if (m & 0x80) push16(sp, pc);
    if (m & 0x40) push16(sp, other);
    if (m & 0x20) push16(sp, c.y);
    if (m & 0x10) push16(sp, c.x);
    if (m & 0x08) push8(sp, c.dp);
    if (m & 0x04) push8(sp, c.b);
    if (m & 0x02) push8(sp, c.a);
    if (m & 0x01) push8(sp, c.cc);
}
static inline void op_pul(uint16_t *sp, uint16_t *other, uint8_t m) {
    if (m & 0x01) c.cc = pull8(sp);
    if (m & 0x02) c.a = pull8(sp);
    if (m & 0x04) c.b = pull8(sp);
    if (m & 0x08) c.dp = pull8(sp);
    if (m & 0x10) c.x = pull16(sp);
    if (m & 0x20) c.y = pull16(sp);
    if (m & 0x40) *other = pull16(sp);
    if (m & 0x80) c.pc = pull16(sp);
}

static inline void push_all(uint16_t pc) { op_psh(&c.s, c.u, 0xFF, pc); }

static inline void op_rti(void) {
    c.cc = pull8(&c.s);
    if (c.cc & CC_E) {
        c.a = pull8(&c.s); c.b = pull8(&c.s); c.dp = pull8(&c.s);
        c.x = pull16(&c.s); c.y = pull16(&c.s); c.u = pull16(&c.s);
        cycles -= 9;
    }
    c.pc = pull16(&c.s);
}

static inline void take_irq(void) {
    c.cc |= CC_E;
    push_all(c.pc);
    c.cc |= CC_I;
    irq_line = 0;                 /* HOLD_LINE: se libera al atenderla */
    c.pc = RD16(0xFFF8);
    cycles -= 19;
}

/* TFR/EXG: códigos de registro del postbyte */
static inline uint16_t reg_get(int r) {
    switch (r) {
    case 0: return D;      case 1: return c.x;  case 2: return c.y;
    case 3: return c.u;    case 4: return c.s;  case 5: return c.pc;
    case 8: return 0xFF00 | c.a;  case 9: return 0xFF00 | c.b;
    case 10: return 0xFF00 | c.cc; case 11: return 0xFF00 | c.dp;
    }
    return 0xFFFF;
}
static inline void reg_set(int r, uint16_t v) {
    switch (r) {
    case 0: SET_D(v); break; case 1: c.x = v; break; case 2: c.y = v; break;
    case 3: c.u = v; break;  case 4: c.s = v; break; case 5: c.pc = v; break;
    case 8: c.a = v & 0xFF; break;  case 9: c.b = v & 0xFF; break;
    case 10: c.cc = v & 0xFF; break; case 11: c.dp = v & 0xFF; break;
    }
}
static inline void op_tfr(uint8_t pb) { reg_set(pb & 15, reg_get(pb >> 4)); }
static inline void op_exg(uint8_t pb) {
    uint16_t t = reg_get(pb >> 4);
    reg_set(pb >> 4, reg_get(pb & 15));
    reg_set(pb & 15, t);
}

#endif
