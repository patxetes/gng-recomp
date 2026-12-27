#ifndef GNG_YM2203_H
#define GNG_YM2203_H

#include <stdint.h>

/* Un operador FM */
typedef struct {
    uint32_t phase;          /* acumulador de fase (20 bits) */
    uint32_t inc;            /* incremento por muestra */
    int dt, mul, tl, ks, ar, dr, sr, sl, rr;
    int env;                 /* atenuación de la envolvente, 0 (máx.) .. 1023 (silencio) */
    int state;               /* 0 ataque, 1 decaimiento, 2 sostenido, 3 liberación */
    int key;
} ym_op_t;

typedef struct {
    ym_op_t op[4];           /* en orden S1 S2 S3 S4 (los de los diagramas de algoritmo) */
    int fnum, block, kc;
    int fb, alg;
    int fb_out[2];           /* dos últimas salidas del operador 1 (realimentación) */
    int fnum3[3], block3[3]; /* modo especial del canal 3 */
} ym_ch_t;

typedef struct {
    /* FM */
    ym_ch_t ch[3];
    uint8_t reg[256];
    uint8_t addr;
    uint8_t fnum_hi_latch, fnum3_hi_latch;
    int ch3_mode;
    uint32_t eg_cnt, eg_timer;
    /* SSG (compatible AY-3-8910) */
    int tone_cnt[3], tone_out[3];
    int noise_cnt, noise_lfsr, noise_out;
    int env_cnt, env_step, env_hold, env_alt, env_att, env_holding;
    double ssg_frac;
    /* timers */
    int timer_a, timer_b, status;
} ym2203_t;

void ym2203_reset(ym2203_t *y);
int ym2203_valid(const ym2203_t *y);      /* 0 si algún valor se sale de las tablas (fichero dañado) */
void ym2203_write(ym2203_t *y, int port, uint8_t v);   /* port 0 = dirección, 1 = dato */
uint8_t ym2203_read(ym2203_t *y, int port);

/* Genera UNA muestra a la frecuencia del chip (reloj / 72).
   fm[3]: los tres canales FM (±8192); ssg[3]: los tres canales SSG (0..1) */
void ym2203_sample(ym2203_t *y, int fm[3], float ssg[3]);

#endif
