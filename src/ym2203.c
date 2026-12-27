/*
 * ym2203.c - Yamaha YM2203 (OPN): 3 canales FM de 4 operadores + SSG.
 *
 * Escrito a partir de la documentación del chip (y de cómo la interpretan los
 * emuladores conocidos, p. ej. el fm.c clásico de MAME):
 *   - Generador de fase de 20 bits: inc = ((fnum << block) >> 1 + detune) * mul
 *   - Envolvente de 10 bits (0,09375 dB por paso) con ataque/decaimiento/
 *     sostenido/liberación, escalado por tecla y nivel total.
 *   - Seno en tabla de 1024 puntos, modulación de fase entre operadores,
 *     realimentación del operador 1 y los 8 algoritmos.
 *   - SSG: tres tonos cuadrados, ruido (LFSR de 17 bits) y envolvente, con el
 *     mismo reloj que el chip (tono = reloj / (16 x periodo)).
 * Con el preescalado por defecto (/6), una muestra FM cada 72 ciclos de reloj.
 */
#include <math.h>
#include <string.h>

#include "ym2203.h"

enum { EG_ATT = 0, EG_DEC, EG_SUS, EG_REL };
#define ENV_MAX 1023

static int sin_tab[1024];          /* seno con signo, 14 bits */
static int gain_tab[ENV_MAX + 1];  /* atenuación -> ganancia (escala 1<<12) */
static int tables_ready;

static const uint8_t dt_tab[4][32] = {
    {0},
    {0,0,0,0,1,1,1,1,1,1,1,1,2,2,2,2,2,3,3,3,4,4,4,5,5,6,6,7,8,8,8,8},
    {1,1,1,1,2,2,2,2,2,3,3,3,4,4,4,5,5,6,6,7,8,8,9,10,11,12,13,14,16,16,16,16},
    {2,2,2,2,2,3,3,3,4,4,4,5,5,6,6,7,8,8,9,10,11,12,13,14,16,17,19,20,22,22,22,22},
};
static const uint8_t kc_note[16] = {0,0,0,0,0,0,0,1,2,3,3,3,3,3,3,3};

/* Incrementos de la envolvente (fm.c): fila según la velocidad, columna según el ciclo */
static const uint8_t eg_inc[19][8] = {
    {0,1,0,1,0,1,0,1}, {0,1,0,1,1,1,0,1}, {0,1,1,1,0,1,1,1}, {0,1,1,1,1,1,1,1},
    {1,1,1,1,1,1,1,1}, {1,1,1,2,1,1,1,2}, {1,2,1,2,1,2,1,2}, {1,2,2,2,1,2,2,2},
    {2,2,2,2,2,2,2,2}, {2,2,2,4,2,2,2,4}, {2,4,2,4,2,4,2,4}, {2,4,4,4,2,4,4,4},
    {4,4,4,4,4,4,4,4}, {4,4,4,8,4,4,4,8}, {4,8,4,8,4,8,4,8}, {4,8,8,8,4,8,8,8},
    {8,8,8,8,8,8,8,8}, {16,16,16,16,16,16,16,16}, {0,0,0,0,0,0,0,0},
};

static void init_tables(void) {
    for (int i = 0; i < 1024; i++)
        sin_tab[i] = (int)lrint(sin((i + 0.5) * 2 * M_PI / 1024) * 8191);
    for (int a = 0; a <= ENV_MAX; a++)
        gain_tab[a] = (int)lrint(pow(10.0, -(a * 0.09375) / 20.0) * 4096);
    gain_tab[ENV_MAX] = 0;
    tables_ready = 1;
}

void ym2203_reset(ym2203_t *y) {
    if (!tables_ready) init_tables();
    memset(y, 0, sizeof *y);
    for (int c = 0; c < 3; c++)
        for (int o = 0; o < 4; o++) {
            y->ch[c].op[o].env = ENV_MAX;
            y->ch[c].op[o].state = EG_REL;
            y->ch[c].op[o].mul = 0;
        }
    y->noise_lfsr = 1;
}

#define IN(v, max) ((v) >= 0 && (v) <= (max))
int ym2203_valid(const ym2203_t *y) {
    for (int c = 0; c < 3; c++) {
        const ym_ch_t *ch = &y->ch[c];
        for (int o = 0; o < 4; o++) {
            const ym_op_t *op = &ch->op[o];
            if (!IN(op->env, ENV_MAX) || !IN(op->state, 3) || !IN(op->tl, 127) || !IN(op->ks, 3) || !IN(op->ar, 31) ||
                !IN(op->dr, 31) || !IN(op->sr, 31) || !IN(op->sl, 15) || !IN(op->rr, 15) || !IN(op->mul, 15) || !IN(op->dt, 7))
                return 0;
        }
        if (!IN(ch->fnum, 2047) || !IN(ch->block, 7) || !IN(ch->kc, 31) || !IN(ch->fb, 7) || !IN(ch->alg, 7)) return 0;
        for (int i = 0; i < 3; i++) if (!IN(ch->fnum3[i], 2047) || !IN(ch->block3[i], 7)) return 0;
        for (int i = 0; i < 2; i++) if (ch->fb_out[i] < -16384 || ch->fb_out[i] > 16384) return 0;
    }
    return IN(y->env_att, 15) && IN(y->env_step, 16) && y->ssg_frac >= 0 && y->ssg_frac < 1;
}

/* Registros 0x30-0x9F: slot (reg>>2)&3 = 0,1,2,3 -> operadores S1, S3, S2, S4 */
static const int slot_to_op[4] = {0, 2, 1, 3};

static void update_freq(ym_ch_t *ch, int chnum, int ch3_mode) {
    ch->kc = ch->block << 2 | kc_note[ch->fnum >> 7];
    for (int o = 0; o < 4; o++) {
        ym_op_t *op = &ch->op[o];
        int fnum = ch->fnum, block = ch->block;
        if (chnum == 2 && ch3_mode && o < 3) {
            /* modo especial: S1 <- A9/AD, S2 <- AA/AE, S3 <- A8/AC */
            static const int idx[3] = {1, 2, 0};
            fnum = ch->fnum3[idx[o]];
            block = ch->block3[idx[o]];
        }
        int kc = block << 2 | kc_note[fnum >> 7];
        int base = (fnum << block) >> 1;
        int dt = dt_tab[op->dt & 3][kc];
        if (op->dt & 4) dt = -dt;
        int f = (base + dt) & 0x1FFFF;
        op->inc = op->mul ? (uint32_t)(f * op->mul) : (uint32_t)(f >> 1);
    }
}

static void key_on(ym_op_t *op) {
    if (op->key) return;
    op->key = 1;
    op->phase = 0;
    op->state = EG_ATT;
}
static void key_off(ym_op_t *op) {
    if (!op->key) return;
    op->key = 0;
    op->state = EG_REL;
}

static void write_fm(ym2203_t *y, int r, uint8_t v) {
    y->reg[r] = v;
    if (r == 0x27) {
        int mode = v >> 6;
        if (mode != y->ch3_mode) { y->ch3_mode = mode; update_freq(&y->ch[2], 2, mode); }
        if (v & 0x10) y->status &= ~1;
        if (v & 0x20) y->status &= ~2;
        return;
    }
    if (r == 0x24 || r == 0x25) { y->timer_a = 0; return; }
    if (r == 0x26) { y->timer_b = 0; return; }
    if (r == 0x28) {
        int c = v & 3;
        if (c == 3) return;
        ym_ch_t *ch = &y->ch[c];
        /* bits 4..7 = S1 S2 S3 S4 */
        for (int o = 0; o < 4; o++) {
            if (v & (0x10 << o)) key_on(&ch->op[o]); else key_off(&ch->op[o]);
        }
        return;
    }
    if (r >= 0x30 && r < 0xA0) {
        int c = r & 3;
        if (c == 3) return;
        ym_ch_t *ch = &y->ch[c];
        ym_op_t *op = &ch->op[slot_to_op[(r >> 2) & 3]];
        switch (r & 0xF0) {
        case 0x30: op->dt = (v >> 4) & 7; op->mul = v & 15; update_freq(ch, c, y->ch3_mode); break;
        case 0x40: op->tl = v & 0x7F; break;
        case 0x50: op->ks = v >> 6; op->ar = v & 0x1F; break;
        case 0x60: op->dr = v & 0x1F; break;
        case 0x70: op->sr = v & 0x1F; break;
        case 0x80: op->sl = v >> 4; op->rr = v & 15; break;
        default: break;   /* 0x90: SSG-EG, no usado */
        }
        return;
    }
    if (r >= 0xA0 && r <= 0xA2) {
        ym_ch_t *ch = &y->ch[r - 0xA0];
        ch->fnum = (y->fnum_hi_latch & 7) << 8 | v;
        ch->block = (y->fnum_hi_latch >> 3) & 7;
        update_freq(ch, r - 0xA0, y->ch3_mode);
        return;
    }
    if (r >= 0xA4 && r <= 0xA6) { y->fnum_hi_latch = v; return; }
    if (r >= 0xA8 && r <= 0xAA) {
        ym_ch_t *ch = &y->ch[2];
        ch->fnum3[r - 0xA8] = (y->fnum3_hi_latch & 7) << 8 | v;
        ch->block3[r - 0xA8] = (y->fnum3_hi_latch >> 3) & 7;
        update_freq(ch, 2, y->ch3_mode);
        return;
    }
    if (r >= 0xAC && r <= 0xAE) { y->fnum3_hi_latch = v; return; }
    if (r >= 0xB0 && r <= 0xB2) {
        ym_ch_t *ch = &y->ch[r - 0xB0];
        ch->fb = (v >> 3) & 7;
        ch->alg = v & 7;
        return;
    }
}

void ym2203_write(ym2203_t *y, int port, uint8_t v) {
    if (!(port & 1)) { y->addr = v; return; }
    int r = y->addr;
    if (r < 0x10) {
        y->reg[r] = v;
        if (r == 13) {   /* nueva forma de envolvente SSG: reinicio */
            y->env_step = 0;
            y->env_cnt = 0;
            y->env_holding = 0;
            y->env_att = (v & 4) ? 0 : 15;   /* ataque: empieza abajo */
        }
        return;
    }
    write_fm(y, r, v);
}

uint8_t ym2203_read(ym2203_t *y, int port) {
    if (!(port & 1)) return (uint8_t)y->status;   /* bit 7 (ocupado) siempre 0 */
    return y->addr < 0x10 ? y->reg[y->addr] : 0;
}

/* ---- envolvente FM ---- */
static void eg_step(ym2203_t *y, ym_ch_t *ch) {
    for (int o = 0; o < 4; o++) {
        ym_op_t *op = &ch->op[o];
        int r;
        switch (op->state) {
        case EG_ATT: r = op->ar ? op->ar * 2 : 0; break;
        case EG_DEC: r = op->dr ? op->dr * 2 : 0; break;
        case EG_SUS: r = op->sr ? op->sr * 2 : 0; break;
        default: r = op->rr * 4 + 2; break;
        }
        if (r) {
            r += ch->kc >> (3 - op->ks);
            if (r > 63) r = 63;
        }
        if (op->state == EG_ATT && r >= 62) {
            op->env = 0;
            op->state = EG_DEC;
            continue;
        }
        int sel, shift;
        if (r == 0) { sel = 18; shift = 0; }
        else if (r < 48) { sel = r & 3; shift = 11 - (r >> 2); }
        else if (r < 60) { sel = 4 + (r - 48); shift = 0; }
        else { sel = 16; shift = 0; }
        if (y->eg_cnt & ((1u << shift) - 1)) continue;
        int inc = eg_inc[sel][(y->eg_cnt >> shift) & 7];
        if (!inc) continue;
        switch (op->state) {
        case EG_ATT:
            op->env += (~op->env * inc) >> 4;
            if (op->env <= 0) { op->env = 0; op->state = EG_DEC; }
            break;
        case EG_DEC: {
            int sl = op->sl == 15 ? 0x3E0 : op->sl << 5;
            op->env += inc;
            if (op->env >= sl) op->state = EG_SUS;
            break;
        }
        default:
            op->env += inc;
            break;
        }
        if (op->env > ENV_MAX) op->env = ENV_MAX;
    }
}

static inline int op_out(ym_op_t *op, int mod) {
    int att = op->env + (op->tl << 3);
    if (att >= ENV_MAX) return 0;
    int idx = (int)((op->phase >> 10) + (unsigned)mod) & 1023;
    return (sin_tab[idx] * gain_tab[att]) >> 12;
}

static int channel_sample(ym_ch_t *ch) {
    ym_op_t *o = ch->op;
    int fbmod = ch->fb ? (ch->fb_out[0] + ch->fb_out[1]) >> (10 - ch->fb) : 0;
    int s1 = op_out(&o[0], fbmod);
    ch->fb_out[0] = ch->fb_out[1];
    ch->fb_out[1] = s1;
    int s2, s3, out;
    /* la modulación entra en la fase dividida por 2 (como en el chip) */
    switch (ch->alg) {
    case 0: s2 = op_out(&o[1], s1 >> 1); s3 = op_out(&o[2], s2 >> 1); out = op_out(&o[3], s3 >> 1); break;
    case 1: s2 = op_out(&o[1], 0); s3 = op_out(&o[2], (s1 + s2) >> 1); out = op_out(&o[3], s3 >> 1); break;
    case 2: s2 = op_out(&o[1], 0); s3 = op_out(&o[2], s2 >> 1); out = op_out(&o[3], (s1 + s3) >> 1); break;
    case 3: s2 = op_out(&o[1], s1 >> 1); s3 = op_out(&o[2], 0); out = op_out(&o[3], (s2 + s3) >> 1); break;
    case 4: s2 = op_out(&o[1], s1 >> 1); s3 = op_out(&o[2], 0); out = s2 + op_out(&o[3], s3 >> 1); break;
    case 5: out = op_out(&o[1], s1 >> 1) + op_out(&o[2], s1 >> 1) + op_out(&o[3], s1 >> 1); break;
    case 6: out = op_out(&o[1], s1 >> 1) + op_out(&o[2], 0) + op_out(&o[3], 0); break;
    default: out = s1 + op_out(&o[1], 0) + op_out(&o[2], 0) + op_out(&o[3], 0); break;
    }
    for (int i = 0; i < 4; i++) o[i].phase = (o[i].phase + o[i].inc) & 0xFFFFF;
    if (out > 8191) out = 8191;
    if (out < -8192) out = -8192;
    return out;
}

/* ---- SSG ---- */
static const float ssg_vol[16] = {
    0.0f, 0.0078f, 0.0110f, 0.0156f, 0.0221f, 0.0312f, 0.0441f, 0.0624f,
    0.0883f, 0.1249f, 0.1766f, 0.2498f, 0.3533f, 0.4996f, 0.7066f, 1.0f,
};

static void ssg_tick(ym2203_t *y) {
    /* Un "tick" = 8 ciclos de reloj del SSG */
    for (int c = 0; c < 3; c++) {
        int period = (y->reg[c * 2] | (y->reg[c * 2 + 1] & 15) << 8);
        if (!period) period = 1;
        if (++y->tone_cnt[c] >= period) { y->tone_cnt[c] = 0; y->tone_out[c] ^= 1; }
    }
    int np = y->reg[6] & 31;
    if (!np) np = 1;
    if (++y->noise_cnt >= np * 2) {
        y->noise_cnt = 0;
        int bit = (y->noise_lfsr ^ (y->noise_lfsr >> 3)) & 1;
        y->noise_lfsr = (y->noise_lfsr >> 1) | (bit << 16);
        y->noise_out = y->noise_lfsr & 1;
    }
    int ep = y->reg[11] | y->reg[12] << 8;
    if (!ep) ep = 1;
    if (++y->env_cnt >= ep * 2) {
        y->env_cnt = 0;
        if (!y->env_holding) {
            int shape = y->reg[13];
            y->env_step++;
            if (y->env_step < 16) {
                y->env_att = (shape & 4) ? y->env_step : 15 - y->env_step;
            } else {
                int cont = shape & 8, alt = shape & 2, hold = shape & 1;
                if (!cont) { y->env_att = 0; y->env_holding = 1; }
                else if (hold) {
                    int last = (shape & 4) ? 15 : 0;
                    y->env_att = alt ? 15 - last : last;
                    y->env_holding = 1;
                } else {
                    if (alt) y->reg[13] ^= 4;
                    y->env_step = 0;
                    y->env_att = (y->reg[13] & 4) ? 0 : 15;
                }
            }
        }
    }
}

void ym2203_sample(ym2203_t *y, int fm[3], float ssg[3]) {
    /* FM */
    for (int c = 0; c < 3; c++) fm[c] = channel_sample(&y->ch[c]);
    if (++y->eg_timer >= 3) {          /* la envolvente avanza cada 3 muestras */
        y->eg_timer = 0;
        y->eg_cnt++;
        for (int c = 0; c < 3; c++) eg_step(y, &y->ch[c]);
    }

    /* Timers (solo se cuentan; este juego no los usa) */
    if (y->reg[0x27] & 1) {
        int ta = 1024 - ((y->reg[0x24] << 2) | (y->reg[0x25] & 3));
        if (++y->timer_a >= ta) { y->timer_a = 0; if (y->reg[0x27] & 4) y->status |= 1; }
    }
    if (y->reg[0x27] & 2) {
        int tb = (256 - y->reg[0x26]) * 16;
        if (++y->timer_b >= tb) { y->timer_b = 0; if (y->reg[0x27] & 8) y->status |= 2; }
    }

    /* SSG: al reloj del chip, un tick cada 8 ciclos -> 9 ticks por muestra FM.
       (Comprobado contra MAME: con reloj/2 todos los efectos salían una octava
       más graves.) */
    float acc[3] = {0, 0, 0};
    int n = 0;
    y->ssg_frac += 9.0;
    while (y->ssg_frac >= 1.0) {
        y->ssg_frac -= 1.0;
        ssg_tick(y);
        uint8_t mix = y->reg[7];
        for (int c = 0; c < 3; c++) {
            int tone_en = !(mix & (1 << c)), noise_en = !(mix & (8 << c));
            int on = (!tone_en || y->tone_out[c]) && (!noise_en || y->noise_out);
            int vreg = y->reg[8 + c];
            int vol = (vreg & 0x10) ? y->env_att : (vreg & 15);
            acc[c] += on ? ssg_vol[vol] : 0.0f;
        }
        n++;
    }
    for (int c = 0; c < 3; c++) ssg[c] = n ? acc[c] / n : 0.0f;
}
