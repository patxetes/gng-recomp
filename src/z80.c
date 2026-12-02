/*
 * z80.c - Intérprete del Zilog Z80 para la CPU de sonido.
 *
 * Decodifica los opcodes por campos de bits (x, y, z, p, q), el método
 * clásico descrito en "Decoding Z80 Opcodes" (z80.info). Incluye todas las
 * instrucciones documentadas, los prefijos CB, ED, DD y FD, y los modos de
 * interrupción 0, 1 y 2. Los ciclos (T-states) son los del manual de Zilog.
 */
#include "z80.h"

enum { FC = 0x01, FN = 0x02, FP = 0x04, FX = 0x08, FH = 0x10, FY = 0x20, FZ = 0x40, FS = 0x80 };

static uint8_t sz53p[256];   /* flags S, Z, 5, 3 y paridad de cada byte */
static int tables_ready;

static void init_tables(void) {
    for (int i = 0; i < 256; i++) {
        int p = 0;
        for (int b = 0; b < 8; b++) p ^= (i >> b) & 1;
        sz53p[i] = (uint8_t)((i & (FS | FY | FX)) | (i ? 0 : FZ) | (p ? 0 : FP));
    }
    tables_ready = 1;
}

void z80_reset(z80_t *z) {
    if (!tables_ready) init_tables();
    uint8_t keep_line = (uint8_t)z->irq_line;
    *z = (z80_t){0};
    z->irq_line = keep_line;
    z->a = z->f = 0xFF;
    z->sp = 0xFFFF;
}

/* ---- acceso a registros ---- */
#define BC ((uint16_t)(z->b << 8 | z->c))
#define DE ((uint16_t)(z->d << 8 | z->e))
#define HL ((uint16_t)(z->h << 8 | z->l))

static inline uint8_t fetch(z80_t *z) { return z80_read(z->pc++); }
static inline uint16_t fetch16(z80_t *z) { uint16_t lo = fetch(z); return (uint16_t)(lo | fetch(z) << 8); }
static inline uint16_t rd16(uint16_t a) { return (uint16_t)(z80_read(a) | z80_read((uint16_t)(a + 1)) << 8); }
static inline void wr16(uint16_t a, uint16_t v) { z80_write(a, v & 0xFF); z80_write((uint16_t)(a + 1), v >> 8); }
static inline void push(z80_t *z, uint16_t v) { z->sp -= 2; wr16(z->sp, v); }
static inline uint16_t pop(z80_t *z) { uint16_t v = rd16(z->sp); z->sp += 2; return v; }

/* idx: 0 = HL, 1 = IX, 2 = IY (prefijos DD/FD) */
static inline uint16_t get_hl(z80_t *z, int idx) { return idx == 0 ? HL : idx == 1 ? z->ix : z->iy; }
static inline void set_hl(z80_t *z, int idx, uint16_t v) {
    if (idx == 0) { z->h = v >> 8; z->l = v & 0xFF; }
    else if (idx == 1) z->ix = v; else z->iy = v;
}
static uint16_t get_rp(z80_t *z, int p, int idx) {      /* BC DE HL SP */
    switch (p) { case 0: return BC; case 1: return DE; case 2: return get_hl(z, idx); }
    return z->sp;
}
static void set_rp(z80_t *z, int p, int idx, uint16_t v) {
    switch (p) {
    case 0: z->b = v >> 8; z->c = v & 0xFF; break;
    case 1: z->d = v >> 8; z->e = v & 0xFF; break;
    case 2: set_hl(z, idx, v); break;
    default: z->sp = v;
    }
}
static uint16_t get_rp2(z80_t *z, int p, int idx) {     /* BC DE HL AF */
    return p == 3 ? (uint16_t)(z->a << 8 | z->f) : get_rp(z, p, idx);
}
static void set_rp2(z80_t *z, int p, int idx, uint16_t v) {
    if (p == 3) { z->a = v >> 8; z->f = v & 0xFF; } else set_rp(z, p, idx, v);
}

/* r[]: B C D E H L (HL) A.  Con DD/FD, H/L pasan a ser IXH/IXL salvo si la
   instrucción también usa (IX+d). 'addr' es la dirección para r = 6. */
static uint8_t get_r(z80_t *z, int r, int idx, uint16_t addr) {
    switch (r) {
    case 0: return z->b; case 1: return z->c; case 2: return z->d; case 3: return z->e;
    case 4: return idx == 0 ? z->h : idx == 1 ? z->ix >> 8 : z->iy >> 8;
    case 5: return idx == 0 ? z->l : idx == 1 ? z->ix & 0xFF : z->iy & 0xFF;
    case 6: return z80_read(addr);
    }
    return z->a;
}
static void set_r(z80_t *z, int r, int idx, uint16_t addr, uint8_t v) {
    switch (r) {
    case 0: z->b = v; break; case 1: z->c = v; break; case 2: z->d = v; break; case 3: z->e = v; break;
    case 4:
        if (idx == 0) z->h = v;
        else if (idx == 1) z->ix = (uint16_t)((z->ix & 0xFF) | v << 8);
        else z->iy = (uint16_t)((z->iy & 0xFF) | v << 8);
        break;
    case 5:
        if (idx == 0) z->l = v;
        else if (idx == 1) z->ix = (uint16_t)((z->ix & 0xFF00) | v);
        else z->iy = (uint16_t)((z->iy & 0xFF00) | v);
        break;
    case 6: z80_write(addr, v); break;
    default: z->a = v;
    }
}

static int cond(z80_t *z, int y) {   /* NZ Z NC C PO PE P M */
    switch (y) {
    case 0: return !(z->f & FZ); case 1: return z->f & FZ;
    case 2: return !(z->f & FC); case 3: return z->f & FC;
    case 4: return !(z->f & FP); case 5: return z->f & FP;
    case 6: return !(z->f & FS);
    }
    return z->f & FS;
}

/* ---- ALU ---- */
static void alu(z80_t *z, int op, uint8_t v) {
    uint8_t a = z->a;
    unsigned r;
    switch (op) {
    case 0: case 1: {   /* ADD, ADC */
        int c = (op == 1) && (z->f & FC);
        r = a + v + c;
        z->f = (uint8_t)((sz53p[r & 0xFF] & ~FP) | ((a ^ v ^ r) & FH) |
                         (((a ^ ~v) & (a ^ r) & 0x80) ? FP : 0) | (r > 0xFF ? FC : 0));
        z->a = (uint8_t)r;
        return;
    }
    case 2: case 3: case 7: {   /* SUB, SBC, CP */
        int c = (op == 3) && (z->f & FC);
        r = a - v - c;
        uint8_t res = (uint8_t)r;
        z->f = (uint8_t)((sz53p[res] & ~(FP | FX | FY)) | FN | ((a ^ v ^ r) & FH) |
                         (((a ^ v) & (a ^ r) & 0x80) ? FP : 0) | ((r & 0x100) ? FC : 0));
        if (op == 7) z->f = (uint8_t)((z->f & ~(FX | FY)) | (v & (FX | FY)));
        else { z->f = (uint8_t)((z->f & ~(FX | FY)) | (res & (FX | FY))); z->a = res; }
        return;
    }
    case 4: z->a &= v; z->f = sz53p[z->a] | FH; return;
    case 5: z->a ^= v; z->f = sz53p[z->a]; return;
    case 6: z->a |= v; z->f = sz53p[z->a]; return;
    }
}

static uint8_t inc8(z80_t *z, uint8_t v) {
    uint8_t r = (uint8_t)(v + 1);
    z->f = (uint8_t)((z->f & FC) | (sz53p[r] & ~FP) | ((v & 0x0F) == 0x0F ? FH : 0) | (v == 0x7F ? FP : 0));
    return r;
}
static uint8_t dec8(z80_t *z, uint8_t v) {
    uint8_t r = (uint8_t)(v - 1);
    z->f = (uint8_t)((z->f & FC) | (sz53p[r] & ~FP) | FN | ((v & 0x0F) == 0 ? FH : 0) | (v == 0x80 ? FP : 0));
    return r;
}

static uint8_t rot(z80_t *z, int op, uint8_t v) {   /* RLC RRC RL RR SLA SRA SLL SRL */
    uint8_t r, c;
    switch (op) {
    case 0: c = v >> 7; r = (uint8_t)(v << 1 | c); break;
    case 1: c = v & 1; r = (uint8_t)(v >> 1 | c << 7); break;
    case 2: c = v >> 7; r = (uint8_t)(v << 1 | (z->f & FC)); break;
    case 3: c = v & 1; r = (uint8_t)(v >> 1 | (z->f & FC) << 7); break;
    case 4: c = v >> 7; r = (uint8_t)(v << 1); break;
    case 5: c = v & 1; r = (uint8_t)((v >> 1) | (v & 0x80)); break;
    case 6: c = v >> 7; r = (uint8_t)(v << 1 | 1); break;
    default: c = v & 1; r = v >> 1; break;
    }
    z->f = sz53p[r] | c;
    return r;
}

static uint16_t add16(z80_t *z, uint16_t a, uint16_t b) {
    uint32_t r = (uint32_t)a + b;
    z->f = (uint8_t)((z->f & (FS | FZ | FP)) | (((a ^ b ^ r) >> 8) & FH) |
                     ((r >> 8) & (FX | FY)) | (r > 0xFFFF ? FC : 0));
    return (uint16_t)r;
}
static uint16_t adc16(z80_t *z, uint16_t a, uint16_t b) {
    uint32_t r = (uint32_t)a + b + (z->f & FC);
    uint16_t res = (uint16_t)r;
    z->f = (uint8_t)(((res >> 8) & (FS | FX | FY)) | (res ? 0 : FZ) | (((a ^ b ^ r) >> 8) & FH) |
                     (((a ^ ~b) & (a ^ r) & 0x8000) ? FP : 0) | (r > 0xFFFF ? FC : 0));
    return res;
}
static uint16_t sbc16(z80_t *z, uint16_t a, uint16_t b) {
    uint32_t r = (uint32_t)a - b - (z->f & FC);
    uint16_t res = (uint16_t)r;
    z->f = (uint8_t)(((res >> 8) & (FS | FX | FY)) | (res ? 0 : FZ) | (((a ^ b ^ r) >> 8) & FH) | FN |
                     (((a ^ b) & (a ^ r) & 0x8000) ? FP : 0) | ((r & 0x10000) ? FC : 0));
    return res;
}

static void daa(z80_t *z) {
    uint8_t a = z->a, corr = 0, c = z->f & FC;
    if ((z->f & FH) || (a & 0x0F) > 9) corr |= 0x06;
    if (c || a > 0x99) { corr |= 0x60; c = FC; }
    uint8_t r = (z->f & FN) ? (uint8_t)(a - corr) : (uint8_t)(a + corr);
    z->f = (uint8_t)(sz53p[r] | c | (z->f & FN) | ((a ^ r) & FH));
    z->a = r;
}

/* ---- prefijo CB (y DD CB d / FD CB d) ---- */
static int exec_cb(z80_t *z, int idx) {
    uint16_t addr = HL;
    int8_t d = 0;
    if (idx) { d = (int8_t)fetch(z); addr = (uint16_t)(get_hl(z, idx) + d); }
    uint8_t op = fetch(z);
    int x = op >> 6, y = (op >> 3) & 7, r = op & 7;
    int mem = idx || r == 6;
    uint8_t v = mem ? z80_read(addr) : get_r(z, r, 0, 0);
    uint8_t res;
    switch (x) {
    case 0: res = rot(z, y, v); break;
    case 1: {
        uint8_t t = v & (1 << y);
        z->f = (uint8_t)((z->f & FC) | FH | (t ? 0 : (FZ | FP)) | (t & FS) |
                         ((mem ? (addr >> 8) : v) & (FX | FY)));
        return idx ? 20 : (r == 6 ? 12 : 8);
    }
    case 2: res = v & (uint8_t)~(1 << y); break;
    default: res = v | (uint8_t)(1 << y); break;
    }
    if (mem) {
        z80_write(addr, res);
        if (idx && r != 6) set_r(z, r, 0, 0, res);   /* no documentado: copia en el registro */
    } else {
        set_r(z, r, 0, 0, res);
    }
    return idx ? 23 : (r == 6 ? 15 : 8);
}

/* ---- prefijo ED ---- */
static int exec_ed(z80_t *z) {
    uint8_t op = fetch(z);
    int x = op >> 6, y = (op >> 3) & 7, zz = op & 7, p = y >> 1, q = y & 1;
    if (x == 1) {
        switch (zz) {
        case 0: { uint8_t v = z80_in(BC); if (y != 6) set_r(z, y, 0, 0, v);
                  z->f = (uint8_t)((z->f & FC) | sz53p[v]); return 12; }
        case 1: z80_out(BC, y == 6 ? 0 : get_r(z, y, 0, 0)); return 12;
        case 2: set_hl(z, 0, q ? adc16(z, HL, get_rp(z, p, 0)) : sbc16(z, HL, get_rp(z, p, 0))); return 15;
        case 3: { uint16_t a = fetch16(z);
                  if (q) set_rp(z, p, 0, rd16(a)); else wr16(a, get_rp(z, p, 0)); return 20; }
        case 4: { uint8_t v = z->a; z->a = 0; alu(z, 2, v); return 8; }       /* NEG */
        case 5: z->iff1 = z->iff2; z->pc = pop(z); return 14;                  /* RETN / RETI */
        case 6: z->im = (uint8_t)((y & 3) == 0 || (y & 3) == 1 ? 0 : (y & 3) - 1); return 8;
        default:
            switch (y) {
            case 0: z->i = z->a; return 9;
            case 1: z->r = z->a; return 9;
            case 2: case 3:
                z->a = y == 2 ? z->i : z->r;
                z->f = (uint8_t)((z->f & FC) | (sz53p[z->a] & ~FP) | (z->iff2 ? FP : 0));
                return 9;
            case 4: { uint8_t m = z80_read(HL);                                  /* RRD */
                      z80_write(HL, (uint8_t)(z->a << 4 | m >> 4));
                      z->a = (uint8_t)((z->a & 0xF0) | (m & 0x0F));
                      z->f = (uint8_t)((z->f & FC) | sz53p[z->a]); return 18; }
            case 5: { uint8_t m = z80_read(HL);                                  /* RLD */
                      z80_write(HL, (uint8_t)(m << 4 | (z->a & 0x0F)));
                      z->a = (uint8_t)((z->a & 0xF0) | (m >> 4));
                      z->f = (uint8_t)((z->f & FC) | sz53p[z->a]); return 18; }
            }
            return 8;
        }
    }
    if (x == 2 && zz <= 3 && y >= 4) {   /* instrucciones de bloque */
        int dir = (y & 1) ? -1 : 1, rep = y >= 6;
        uint16_t bc;
        switch (zz) {
        case 0: {   /* LDI LDD LDIR LDDR */
            uint8_t v = z80_read(HL);
            z80_write(DE, v);
            set_rp(z, 2, 0, (uint16_t)(HL + dir));
            set_rp(z, 1, 0, (uint16_t)(DE + dir));
            bc = (uint16_t)(BC - 1); set_rp(z, 0, 0, bc);
            uint8_t n = (uint8_t)(v + z->a);
            z->f = (uint8_t)((z->f & (FS | FZ | FC)) | (bc ? FP : 0) | (n & FX) | ((n << 4) & FY));
            if (rep && bc) { z->pc -= 2; return 21; }
            return 16;
        }
        case 1: {   /* CPI CPD CPIR CPDR */
            uint8_t v = z80_read(HL);
            uint8_t r = (uint8_t)(z->a - v);
            set_rp(z, 2, 0, (uint16_t)(HL + dir));
            bc = (uint16_t)(BC - 1); set_rp(z, 0, 0, bc);
            z->f = (uint8_t)((z->f & FC) | FN | (sz53p[r] & (FS | FZ)) | ((z->a ^ v ^ r) & FH) | (bc ? FP : 0));
            if (rep && bc && r) { z->pc -= 2; return 21; }
            return 16;
        }
        case 2: {   /* INI IND INIR INDR */
            z80_write(HL, z80_in(BC));
            set_rp(z, 2, 0, (uint16_t)(HL + dir));
            z->b--;
            z->f = (uint8_t)(FN | (z->b ? 0 : FZ) | (z->f & FC));
            if (rep && z->b) { z->pc -= 2; return 21; }
            return 16;
        }
        default: {  /* OUTI OUTD OTIR OTDR */
            uint8_t v = z80_read(HL);
            z->b--;
            z80_out(BC, v);
            set_rp(z, 2, 0, (uint16_t)(HL + dir));
            z->f = (uint8_t)(FN | (z->b ? 0 : FZ) | (z->f & FC));
            if (rep && z->b) { z->pc -= 2; return 21; }
            return 16;
        }
        }
    }
    return 8;   /* ED sin efecto */
}

/* ---- opcodes sin prefijo (con idx para DD/FD) ---- */
static int exec_main(z80_t *z, uint8_t op, int idx) {
    int x = op >> 6, y = (op >> 3) & 7, zz = op & 7, p = y >> 1, q = y & 1;
    int ext = idx ? 4 : 0;       /* los prefijos DD/FD añaden 4 ciclos */

    /* Dirección (HL) o (IX+d) si la instrucción usa r = 6 */
    uint16_t addr = HL;
    int uses_mem = (x == 1 && (y == 6 || zz == 6) && !(y == 6 && zz == 6)) ||
                   (x == 2 && zz == 6) || (x == 0 && (zz == 4 || zz == 5 || zz == 6) && y == 6);
    if (uses_mem && idx) addr = (uint16_t)(get_hl(z, idx) + (int8_t)fetch(z));
    int ridx = uses_mem ? 0 : idx;   /* con (IX+d), H y L son los normales */

    switch (x) {
    case 0:
        switch (zz) {
        case 0:
            switch (y) {
            case 0: return 4;
            case 1: { uint8_t t = z->a; z->a = z->a2; z->a2 = t; t = z->f; z->f = z->f2; z->f2 = t; return 4; }
            case 2: { int8_t d = (int8_t)fetch(z); if (--z->b) { z->pc += d; return 13; } return 8; }
            case 3: { int8_t d = (int8_t)fetch(z); z->pc += d; return 12; }
            default: { int8_t d = (int8_t)fetch(z); if (cond(z, y - 4)) { z->pc += d; return 12; } return 7; }
            }
        case 1:
            if (!q) { set_rp(z, p, idx, fetch16(z)); return 10 + ext; }
            set_hl(z, idx, add16(z, get_hl(z, idx), get_rp(z, p, idx)));
            return 11 + ext;
        case 2:
            switch (y) {   /* y = 2p + q: q = 0 guarda, q = 1 carga */
            case 0: z80_write(BC, z->a); return 7;                       /* LD (BC),A */
            case 1: z->a = z80_read(BC); return 7;                       /* LD A,(BC) */
            case 2: z80_write(DE, z->a); return 7;                       /* LD (DE),A */
            case 3: z->a = z80_read(DE); return 7;                       /* LD A,(DE) */
            case 4: wr16(fetch16(z), get_hl(z, idx)); return 16 + ext;   /* LD (nn),HL */
            case 5: set_hl(z, idx, rd16(fetch16(z))); return 16 + ext;   /* LD HL,(nn) */
            case 6: z80_write(fetch16(z), z->a); return 13;              /* LD (nn),A */
            default: z->a = z80_read(fetch16(z)); return 13;             /* LD A,(nn) */
            }
        case 3:
            set_rp(z, p, idx, (uint16_t)(get_rp(z, p, idx) + (q ? -1 : 1)));
            return 6 + ext;
        case 4: set_r(z, y, ridx, addr, inc8(z, get_r(z, y, ridx, addr)));
                return y == 6 ? (idx ? 23 : 11) : 4 + ext;
        case 5: set_r(z, y, ridx, addr, dec8(z, get_r(z, y, ridx, addr)));
                return y == 6 ? (idx ? 23 : 11) : 4 + ext;
        case 6: set_r(z, y, ridx, addr, fetch(z)); return y == 6 ? (idx ? 19 : 10) : 7 + ext;
        default:
            switch (y) {
            case 0: { uint8_t c = z->a >> 7; z->a = (uint8_t)(z->a << 1 | c);
                      z->f = (uint8_t)((z->f & (FS | FZ | FP)) | (z->a & (FX | FY)) | c); return 4; }
            case 1: { uint8_t c = z->a & 1; z->a = (uint8_t)(z->a >> 1 | c << 7);
                      z->f = (uint8_t)((z->f & (FS | FZ | FP)) | (z->a & (FX | FY)) | c); return 4; }
            case 2: { uint8_t c = z->a >> 7; z->a = (uint8_t)(z->a << 1 | (z->f & FC));
                      z->f = (uint8_t)((z->f & (FS | FZ | FP)) | (z->a & (FX | FY)) | c); return 4; }
            case 3: { uint8_t c = z->a & 1; z->a = (uint8_t)(z->a >> 1 | (z->f & FC) << 7);
                      z->f = (uint8_t)((z->f & (FS | FZ | FP)) | (z->a & (FX | FY)) | c); return 4; }
            case 4: daa(z); return 4;
            case 5: z->a = (uint8_t)~z->a; z->f = (uint8_t)((z->f & (FS | FZ | FP | FC)) | FH | FN | (z->a & (FX | FY))); return 4;
            case 6: z->f = (uint8_t)((z->f & (FS | FZ | FP)) | FC | (z->a & (FX | FY))); return 4;
            default: z->f = (uint8_t)(((z->f & (FS | FZ | FP | FC)) | ((z->f & FC) ? FH : 0) | (z->a & (FX | FY))) ^ FC); return 4;
            }
        }
    case 1:
        if (y == 6 && zz == 6) { z->halted = 1; z->pc--; return 4; }   /* HALT */
        set_r(z, y, (zz == 6) ? 0 : ridx, addr, get_r(z, zz, (y == 6) ? 0 : ridx, addr));
        return (y == 6 || zz == 6) ? (idx ? 19 : 7) : 4 + ext;
    case 2:
        alu(z, y, get_r(z, zz, ridx, addr));
        return zz == 6 ? (idx ? 19 : 7) : 4 + ext;
    default:
        switch (zz) {
        case 0: if (cond(z, y)) { z->pc = pop(z); return 11; } return 5;
        case 1:
            if (!q) { set_rp2(z, p, idx, pop(z)); return 10 + ext; }
            switch (p) {
            case 0: z->pc = pop(z); return 10;
            case 1: { uint8_t t;
                      t = z->b; z->b = z->b2; z->b2 = t; t = z->c; z->c = z->c2; z->c2 = t;
                      t = z->d; z->d = z->d2; z->d2 = t; t = z->e; z->e = z->e2; z->e2 = t;
                      t = z->h; z->h = z->h2; z->h2 = t; t = z->l; z->l = z->l2; z->l2 = t; return 4; }
            case 2: z->pc = get_hl(z, idx); return 4 + ext;
            default: z->sp = get_hl(z, idx); return 6 + ext;
            }
        case 2: { uint16_t a = fetch16(z); if (cond(z, y)) z->pc = a; return 10; }
        case 3:
            switch (y) {
            case 0: z->pc = fetch16(z); return 10;
            case 1: return exec_cb(z, idx) + (idx ? 0 : 0);
            case 2: z80_out((uint16_t)(z->a << 8 | fetch(z)), z->a); return 11;
            case 3: z->a = z80_in((uint16_t)(z->a << 8 | fetch(z))); return 11;
            case 4: { uint16_t t = rd16(z->sp); wr16(z->sp, get_hl(z, idx)); set_hl(z, idx, t); return 19 + ext; }
            case 5: { uint8_t t = z->d; z->d = z->h; z->h = t; t = z->e; z->e = z->l; z->l = t; return 4; }
            case 6: z->iff1 = z->iff2 = 0; return 4;
            default: z->iff1 = z->iff2 = 1; z->ei_delay = 1; return 4;
            }
        case 4: { uint16_t a = fetch16(z); if (cond(z, y)) { push(z, z->pc); z->pc = a; return 17; } return 10; }
        case 5:
            if (!q) { push(z, get_rp2(z, p, idx)); return 11 + ext; }
            switch (p) {
            case 0: { uint16_t a = fetch16(z); push(z, z->pc); z->pc = a; return 17; }
            case 1: return exec_main(z, fetch(z), 1);       /* DD */
            case 2: return exec_ed(z);                      /* ED */
            default: return exec_main(z, fetch(z), 2);      /* FD */
            }
        case 6: alu(z, y, fetch(z)); return 7;
        default: push(z, z->pc); z->pc = (uint16_t)(y * 8); return 11;
        }
    }
}

int z80_step(z80_t *z) {
    int c;
    if (z->irq_line && z->iff1 && !z->ei_delay) {
        /* Atender la interrupción (HOLD_LINE: quien la pidió la libera) */
        if (z->halted) { z->halted = 0; z->pc++; }
        z->iff1 = z->iff2 = 0;
        z->irq_line = 0;
        push(z, z->pc);
        if (z->im == 2) { z->pc = rd16((uint16_t)(z->i << 8 | 0xFF)); c = 19; }
        else { z->pc = 0x38; c = 13; }    /* IM 0 con RST 38h en el bus, o IM 1 */
        z->cycles += c;
        return c;
    }
    z->ei_delay = 0;
    z->r = (uint8_t)((z->r & 0x80) | ((z->r + 1) & 0x7F));
    c = exec_main(z, fetch(z), 0);
    z->cycles += c;
    return c;
}
