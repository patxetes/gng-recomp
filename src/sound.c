/*
 * sound.c - La placa de sonido: Z80 + 2 x YM2203.
 *
 * Mapa de memoria del Z80 (gng.cpp de MAME):
 *   0000-7fff  ROM (gg2.bin)
 *   c000-c7ff  RAM
 *   c800       comando recibido del 6809 (lo que este escribe en 3a00)
 *   e000-e001  YM2203 nº 1 (dirección / dato)
 *   e002-e003  YM2203 nº 2
 * Relojes: Z80 a 3 MHz, YM2203 a 1,5 MHz (una muestra cada 72 ciclos, es
 * decir, cada 144 ciclos del Z80). El Z80 recibe una IRQ 4 veces por frame.
 */
#include <math.h>
#include <string.h>

#include "runtime.h"
#include "sound.h"
#include "ym2203.h"
#include "z80.h"

#define Z80_PER_SAMPLE 144
#define CHIP_RATE (1500000.0 / 72.0)
#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif
#define BUF 8192

static const uint8_t *rom;
static uint8_t ram[0x800];
static z80_t z;
static ym2203_t ym[2];
static int sample_clock;               /* ciclos Z80 acumulados hacia la siguiente muestra */

/* Muestras a la frecuencia del chip, izquierda y derecha. Las HIST primeras
   son historia (ya entregadas) para el filtro de remuestreo. */
#define HIST 8
#define TAPS (2 * HIST)
static float chipL[BUF], chipR[BUF];
static int chip_n;
static double resample_pos;            /* en muestras del chip, desde el principio del búfer */

/* Mezcla calibrada contra grabaciones de MAME de los comandos de sonido 01-30
   (tests/sonidos_*.txt): ajuste conjunto sobre 45 efectos y músicas, error
   mediano del 20 %. */
#define GAIN_FM 0.060f
#define GAIN_SSG 0.42f

/* Filtro paso-alto de un polo (~10 Hz): como el condensador de acoplamiento de
   la salida de audio, elimina la componente continua del SSG */
static float hpL_in, hpL_out, hpR_in, hpR_out;

/* ---- Estéreo ----
   La placa tiene un solo altavoz. En estéreo repartimos sus 12 voces por el
   panorama (medido con todos los comandos de sonido de gngb):
   - la música va en las 6 voces FM: las del YM nº 1 son las agudas (FM0 la
     melodía), las del nº 2 las graves (FM0 el bajo). Melodía y bajo, al centro;
     las otras cuatro, abiertas a los lados y cruzadas entre chips.
   - los efectos van en el SSG: los del YM nº 1 un poco a la izquierda y los
     del nº 2 un poco a la derecha.
   Panorama de -1 (izquierda) a +1 (derecha); al centro las dos salidas valen
   lo mismo que en mono, así que MONO es exactamente el sonido de siempre. */
static const float pan_stereo[12] = {
    0.0f, -0.5f, +0.5f,  -0.3f, -0.3f, -0.3f,      /* YM 1: FM0-2, SSG0-2 */
    0.0f, +0.4f, -0.4f,  +0.3f, +0.3f, +0.3f,      /* YM 2 */
};
static float gain_l[12], gain_r[12];
static int out_mode, out_hq;

/* Remuestreo de calidad: interpolación con un sinc enventanado (Blackman) de
   16 coeficientes, cortando a 9,4 kHz (la mitad de la frecuencia del chip,
   con margen). Quita las "imágenes" metálicas que deja la interpolación
   lineal por encima de 10 kHz. */
#define PHASES 512
static float sinc_tab[PHASES + 1][TAPS];

static void init_sinc(void) {
    const double fc = 0.45;            /* corte, en fracción de la frecuencia del chip */
    for (int p = 0; p <= PHASES; p++) {
        double frac = (double)p / PHASES, sum = 0;
        for (int k = 0; k < TAPS; k++) {
            double x = (k - (HIST - 1)) - frac;       /* distancia a la muestra */
            double sinc = x == 0 ? 2 * fc : sin(2 * M_PI * fc * x) / (M_PI * x);
            double w = 0.42 + 0.5 * cos(M_PI * x / HIST) + 0.08 * cos(2 * M_PI * x / HIST);
            if (fabs(x) >= HIST) w = 0;
            sinc_tab[p][k] = (float)(sinc * w);
            sum += sinc * w;
        }
        for (int k = 0; k < TAPS; k++) sinc_tab[p][k] = (float)(sinc_tab[p][k] / sum);
    }
}

void sound_set_output(int mode, int hq) {
    static const float width[3] = { 0.0f, 1.0f, 1.8f };     /* mono, estéreo, amplio */
    out_mode = mode < 0 ? 0 : mode > 2 ? 2 : mode;
    out_hq = hq != 0;
    for (int v = 0; v < 12; v++) {
        float p = pan_stereo[v] * width[out_mode];
        if (p > 0.9f) p = 0.9f;
        if (p < -0.9f) p = -0.9f;
        gain_l[v] = p <= 0 ? 1.0f : 1.0f - p;
        gain_r[v] = p >= 0 ? 1.0f : 1.0f + p;
    }
    if (out_hq && sinc_tab[0][HIST - 1] == 0) init_sinc();
}

static void make_sample(void) {
    float l = 0, r = 0;
    for (int i = 0; i < 2; i++) {
        int fm[3];
        float ssg[3];
        ym2203_sample(&ym[i], fm, ssg);
        for (int c = 0; c < 3; c++) {
            float vf = GAIN_FM * (fm[c] / 8192.0f), vs = GAIN_SSG * ssg[c];
            int a = i * 6 + c, b = a + 3;
            l += vf * gain_l[a] + vs * gain_l[b];
            r += vf * gain_r[a] + vs * gain_r[b];
        }
    }
    float ol = l - hpL_in + 0.997f * hpL_out;
    float or_ = r - hpR_in + 0.997f * hpR_out;
    hpL_in = l; hpL_out = ol;
    hpR_in = r; hpR_out = or_;
    if (chip_n < BUF) { chipL[chip_n] = ol; chipR[chip_n] = or_; chip_n++; }
}

/* Generar las muestras que tocan hasta ahora (se llama antes de cada escritura
   en un YM, para que el cambio caiga en el momento correcto) */
static void catch_up(void) {
    while (sample_clock >= Z80_PER_SAMPLE) {
        sample_clock -= Z80_PER_SAMPLE;
        make_sample();
    }
}

uint8_t z80_read(uint16_t a) {
    if (a < 0x8000) return rom[a];
    if (a >= 0xC000 && a < 0xC800) return ram[a - 0xC000];
    if (a == 0xC800) return board.sound_latch;
    if (a >= 0xE000 && a <= 0xE003) return ym2203_read(&ym[(a >> 1) & 1], a & 1);
    return 0xFF;
}

void z80_write(uint16_t a, uint8_t v) {
    if (a >= 0xC000 && a < 0xC800) { ram[a - 0xC000] = v; return; }
    if (a >= 0xE000 && a <= 0xE003) {
        catch_up();
        ym2203_write(&ym[(a >> 1) & 1], a & 1, v);
    }
}

uint8_t z80_in(uint16_t port) { (void)port; return 0xFF; }
void z80_out(uint16_t port, uint8_t v) { (void)port; (void)v; }

void sound_init(const uint8_t *audiocpu_rom) {
    rom = audiocpu_rom;
    memset(ram, 0, sizeof ram);
    z80_reset(&z);
    ym2203_reset(&ym[0]);
    ym2203_reset(&ym[1]);
    sample_clock = 0;
    memset(chipL, 0, sizeof chipL);
    memset(chipR, 0, sizeof chipR);
    chip_n = HIST;                      /* historia en silencio */
    resample_pos = HIST;
    hpL_in = hpL_out = hpR_in = hpR_out = 0;
    if (!gain_l[0] && !gain_r[0]) sound_set_output(out_mode, out_hq);
}

void sound_irq(void) { z.irq_line = 1; }

void sound_run(int z80_cycles) {
    while (z80_cycles > 0) {
        int c = z80_step(&z);
        z80_cycles -= c;
        sample_clock += c;
        if (sample_clock >= Z80_PER_SAMPLE) catch_up();
    }
}

static inline int16_t to16(float v) {
    if (v > 1.0f) v = 1.0f;
    if (v < -1.0f) v = -1.0f;
    return (int16_t)(v * 32767);
}

int sound_fetch(int16_t *out, int max) {
    /* De CHIP_RATE (20833 Hz) a SOUND_RATE: interpolación lineal (como hasta
       ahora) o con el filtro sinc (calidad alta, 8 muestras de retraso) */
    const double step = CHIP_RATE / SOUND_RATE;
    int n = 0;
    while (n < max) {
        int i = (int)resample_pos;
        double fr = resample_pos - i;
        float l, r;
        if (out_hq) {
            if (i + HIST >= chip_n) break;
            const float *h = sinc_tab[(int)(fr * PHASES + 0.5)];
            const float *pl = chipL + i - (HIST - 1), *pr = chipR + i - (HIST - 1);
            l = r = 0;
            for (int k = 0; k < TAPS; k++) { l += h[k] * pl[k]; r += h[k] * pr[k]; }
        } else {
            if (i >= chip_n) break;
            l = (float)(chipL[i - 1] + (chipL[i] - chipL[i - 1]) * fr);
            r = (float)(chipR[i - 1] + (chipR[i] - chipR[i - 1]) * fr);
        }
        out[2 * n] = to16(l);
        out[2 * n + 1] = to16(r);
        n++;
        resample_pos += step;
    }
    /* Quitar del búfer lo ya consumido, dejando HIST muestras de historia */
    int used = (int)resample_pos - HIST;
    if (used > chip_n - HIST) used = chip_n - HIST;
    if (used > 0) {
        memmove(chipL, chipL + used, (size_t)(chip_n - used) * sizeof(float));
        memmove(chipR, chipR + used, (size_t)(chip_n - used) * sizeof(float));
        chip_n -= used;
        resample_pos -= used;
    }
    return n;
}

/* ---- guardar / cargar ---- */
typedef struct {
    uint8_t ram[0x800];
    z80_t z;
    ym2203_t ym[2];
    int sample_clock;
    float hp[4];
    double resample_pos;
    int chip_n;
    float chipL[512], chipR[512];   /* muestras aún no entregadas (siempre son pocas) */
} sound_state_t;

_Static_assert(sizeof(sound_state_t) <= SOUND_STATE_SIZE, "SOUND_STATE_SIZE pequeño");

void sound_save(uint8_t *buf) {
    sound_state_t *s = (sound_state_t *)buf;
    memcpy(s->ram, ram, sizeof ram);
    s->z = z;
    s->ym[0] = ym[0];
    s->ym[1] = ym[1];
    s->sample_clock = sample_clock;
    s->hp[0] = hpL_in; s->hp[1] = hpL_out; s->hp[2] = hpR_in; s->hp[3] = hpR_out;
    s->resample_pos = resample_pos;
    s->chip_n = chip_n < 512 ? chip_n : 512;
    memcpy(s->chipL, chipL, (size_t)s->chip_n * sizeof(float));
    memcpy(s->chipR, chipR, (size_t)s->chip_n * sizeof(float));
}

int sound_state_valid(const uint8_t *buf) {
    const sound_state_t *s = (const sound_state_t *)buf;
    return s->chip_n >= 0 && s->chip_n <= 512 && s->sample_clock >= 0 && s->sample_clock < 10000 &&
           s->resample_pos >= HIST && s->resample_pos < 1024 && ym2203_valid(&s->ym[0]) && ym2203_valid(&s->ym[1]);
}

void sound_load(const uint8_t *buf) {
    const sound_state_t *s = (const sound_state_t *)buf;
    memcpy(ram, s->ram, sizeof ram);
    z = s->z;
    ym[0] = s->ym[0];
    ym[1] = s->ym[1];
    sample_clock = s->sample_clock;
    hpL_in = s->hp[0]; hpL_out = s->hp[1]; hpR_in = s->hp[2]; hpR_out = s->hp[3];
    resample_pos = s->resample_pos;
    chip_n = s->chip_n;
    memcpy(chipL, s->chipL, (size_t)chip_n * sizeof(float));
    memcpy(chipR, s->chipR, (size_t)chip_n * sizeof(float));
}
