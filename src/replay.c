/*
 * replay.c - Grabación y reproducción de partidas.
 *
 * Fichero:
 *   "GNGINP01"            8 bytes
 *   versión del port      24 bytes (texto)
 *   versión del juego     16 bytes (gngb, makaimurg...)
 *   frames                4 bytes (little endian; 0 si se cortó al grabar)
 *   tamaño de la foto     4 bytes
 *   foto de la placa      (debug_state_write con los extras de los trucos)
 *   frames: repeticiones de 2 bytes + registro de REC_SIZE bytes, hasta el final
 *
 * Registro de cada frame: in_system in_p1 in_p2 dsw1 dsw2 opciones arma
 * diamantes nivel 0. Opciones: bit 0 vidas infinitas, 1 tiempo parado,
 * 2 modo dios, 3 procesador rápido, 4 objetos en los márgenes del 16:9.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "replay.h"
#include "runtime.h"
#include "debug.h"
#include "version.h"
#include "port_version.h"

#define MAGIC "GNGINP01"
#define REC_SIZE 10
#define HEAD (8 + 24 + 16 + 4 + 4)

int rec_mode = REC_IDLE;

static FILE *out;
static uint8_t run_rec[REC_SIZE];
static unsigned run_n, nframes;

static uint8_t *in_buf;                 /* reproducción: el fichero entero */
static size_t in_len, in_pos;
static unsigned in_left;                /* repeticiones que quedan del registro actual */
static uint8_t in_rec[REC_SIZE];
static int32_t saved_cycles;

unsigned rec_frames(void) { return nframes; }

static void put32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i)); }
static uint32_t get32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

static void current(uint8_t *r) {
    r[0] = board.in_system; r[1] = board.in_p1; r[2] = board.in_p2;
    r[3] = board.dsw1; r[4] = board.dsw2;
    r[5] = (uint8_t)((dbg.inf_lives ? 1 : 0) | (dbg.freeze_time ? 2 : 0) | (dbg.god ? 4 : 0) |
                     (cpu_cycles_frame > CYCLES_PER_FRAME ? 8 : 0) | (wide_objects ? 16 : 0));
    r[6] = (uint8_t)(int8_t)dbg.weapon_req;
    r[7] = (uint8_t)(int8_t)dbg.diamond_req;
    r[8] = (uint8_t)dbg.start_level;
    r[9] = 0;
}

static void apply(const uint8_t *r) {
    board.in_system = r[0]; board.in_p1 = r[1]; board.in_p2 = r[2];
    board.dsw1 = r[3]; board.dsw2 = r[4];
    dbg.inf_lives = r[5] & 1; dbg.freeze_time = (r[5] >> 1) & 1; dbg.god = (r[5] >> 2) & 1;
    cpu_cycles_frame = r[5] & 8 ? 2 * CYCLES_PER_FRAME : CYCLES_PER_FRAME;
    wide_objects = (r[5] >> 4) & 1;
    dbg.weapon_req = (int8_t)r[6];
    dbg.diamond_req = (int8_t)r[7];
    dbg.start_level = r[8];
}

static void flush_run(void) {
    if (!run_n || !out) return;
    uint8_t h[2] = { (uint8_t)run_n, (uint8_t)(run_n >> 8) };
    fwrite(h, 1, 2, out);
    fwrite(run_rec, 1, REC_SIZE, out);
    run_n = 0;
}

int rec_start(const char *path) {
    if (rec_mode == REC_PLAYING) play_stop();
    if (rec_mode == REC_RECORDING) rec_stop();
    size_t n = debug_state_size(1);
    uint8_t *st = malloc(n);
    if (!st) return -1;
    debug_state_write(st, 1);
    debug_state_read(st, n, 1);         /* igual que al reproducir */
    out = fopen(path, "wb");
    if (!out) { free(st); return -1; }
    uint8_t h[HEAD] = { 0 };
    memcpy(h, MAGIC, 8);
    snprintf((char *)h + 8, 24, "%s", PORT_VERSION);
    snprintf((char *)h + 32, 16, "%s", version_cur()->id);
    put32(h + 48, 0);
    put32(h + 52, (uint32_t)n);
    fwrite(h, 1, HEAD, out);
    fwrite(st, 1, n, out);
    free(st);
    run_n = nframes = 0;
    rec_mode = REC_RECORDING;
    return 0;
}

void rec_stop(void) {
    if (rec_mode != REC_RECORDING) return;
    flush_run();
    uint8_t c[4];
    put32(c, nframes);
    fseek(out, 48, SEEK_SET);
    fwrite(c, 1, 4, out);
    fclose(out);
    out = NULL;
    rec_mode = REC_IDLE;
}

static uint8_t *read_all(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long n = ftell(f);
    fseek(f, 0, SEEK_SET);
    uint8_t *b = n > 0 ? malloc((size_t)n) : NULL;
    if (b && fread(b, 1, (size_t)n, f) != (size_t)n) { free(b); b = NULL; }
    fclose(f);
    *len = (size_t)n;
    return b;
}

int rec_peek_version(const char *path, char *id, int n) {
    uint8_t h[HEAD];
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    int ok = fread(h, 1, HEAD, f) == HEAD && !memcmp(h, MAGIC, 8);
    fclose(f);
    if (!ok) return -1;
    snprintf(id, (size_t)n, "%.15s", (char *)h + 32);
    return 0;
}

int play_start(const char *path) {
    if (rec_mode == REC_RECORDING) rec_stop();
    if (rec_mode == REC_PLAYING) play_stop();
    size_t len;
    uint8_t *b = read_all(path, &len);
    if (!b) return -1;
    if (len < HEAD || memcmp(b, MAGIC, 8)) { free(b); return -1; }
    size_t n = get32(b + 52);
    if (HEAD + n > len) { free(b); return -1; }
    int32_t cyc = cpu_cycles_frame;
    if (debug_state_read(b + HEAD, n, 1)) { free(b); return -2; }   /* foto de otra versión del port */
    saved_cycles = cyc;
    in_buf = b; in_len = len; in_pos = HEAD + n; in_left = 0;
    nframes = 0;
    rec_mode = REC_PLAYING;
    return 0;
}

void play_stop(void) {
    if (rec_mode != REC_PLAYING) return;
    free(in_buf);
    in_buf = NULL;
    cpu_cycles_frame = saved_cycles;
    rec_mode = REC_IDLE;
}

int rec_frame(void) {
    if (rec_mode == REC_RECORDING) {
        uint8_t r[REC_SIZE];
        current(r);
        if (run_n && (run_n == 0xFFFF || memcmp(r, run_rec, REC_SIZE))) flush_run();
        if (!run_n) memcpy(run_rec, r, REC_SIZE);
        run_n++;
        nframes++;
        return 1;
    }
    if (rec_mode == REC_PLAYING) {
        if (!in_left) {
            if (in_pos + 2 + REC_SIZE > in_len) { play_stop(); return 0; }
            in_left = in_buf[in_pos] | in_buf[in_pos + 1] << 8;
            memcpy(in_rec, in_buf + in_pos + 2, REC_SIZE);
            in_pos += 2 + REC_SIZE;
            if (!in_left) { play_stop(); return 0; }
        }
        apply(in_rec);
        in_left--;
        nframes++;
        return 1;
    }
    return 1;
}
