/*
 * replay.c - Grabación y reproducción de partidas.
 *
 * Fichero:
 *   "GNGINP02"            8 bytes (las "GNGINP01" no tienen la ficha)
 *   versión del port      24 bytes (texto)
 *   versión del juego     16 bytes (gngb, makaimurg...)
 *   frames                4 bytes (little endian; 0 si se cortó al grabar)
 *   tamaño de la foto     4 bytes
 *   ficha                 META_SIZE bytes de texto "clave=valor" por línea
 *                         (solo en la 02): fecha y filtros al empezar; al
 *                         parar, el resumen (trucos, nivel, puntos...)
 *   foto de la placa      (debug_state_write con los extras de los trucos) y, detrás, lo
 *                         que recuerdan el 16:9 y los ganchos (las viejas no lo tienen)
 *   frames: repeticiones de 2 bytes + registro de REC_SIZE bytes, hasta el final
 *
 * Registro de cada frame: in_system in_p1 in_p2 dsw1 dsw2 opciones arma
 * diamantes nivel 0. Opciones: bit 0 vidas infinitas, 1 tiempo parado,
 * 2 modo dios, 3 procesador rápido, 4 objetos en los márgenes del 16:9,
 * 5 márgenes corregidos (B), 6 cámara libre, 7 Arthur llega a los bordes del 16:9 (byte 9: bit 0, como
 * desde GNGMEM02; bit 1, sin suelo en los márgenes en la casa de los Big Man;
 * bit 2, los dos retoques al mapa de video_map_fix).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "replay.h"
#include "runtime.h"
#include "debug.h"
#include "version.h"
#include "port_version.h"
#include "sound.h"
#include "video.h"

#define MAGIC "GNGINP02"
#define MAGIC1 "GNGINP01"
#define META_SIZE 512
#define REC_SIZE 10
#define HEAD (8 + 24 + 16 + 4 + 4)

int rec_mode = REC_IDLE;

static FILE *out;
static char meta_start[META_SIZE];      /* la ficha de la grabación en curso */
static unsigned sum_flags, sum_level, sum_mode;   /* para el resumen */
static unsigned long sum_score;
enum { S_LIVES = 1, S_TIME = 2, S_GOD = 4, S_FAST = 8, S_WEAPON = 16, S_LEVEL = 32, S_DIAMONDS = 64, S_FREECAM = 128 };
static uint8_t run_rec[REC_SIZE];
static unsigned run_n, nframes;

static uint8_t *in_buf;                 /* reproducción: el fichero entero */
static size_t in_len, in_pos;
static unsigned in_left;                /* repeticiones que quedan del registro actual */
static uint8_t in_rec[REC_SIZE];
static int32_t saved_cycles;
static unsigned in_total;               /* frames de la grabación */

/* Fotos de la placa para moverse por la grabación: el estado y por dónde va
   la lectura de las entradas, al principio de un frame */
typedef struct {
    uint8_t *st;
    size_t pos;
    unsigned left;
    uint8_t rec[REC_SIZE];
} snap_t;
static snap_t *keys;                    /* una cada PLAY_KEY frames */
static unsigned nkeys, capkeys;
static snap_t seg[PLAY_KEY];            /* el tramo que se está rebobinando */
static int seg_key = -1;

/* Marca de lo que va detrás de la placa. SUBIR EL NÚMERO si cambian wide_vars (video.c) o mem
   (debug.c): las grabaciones de antes se siguen abriendo, solo con la placa */
#define MEM_MAGIC "GNGMEM02"
#define MEM_MAGIC1 "GNGMEM01"       /* sin edge_cam ni playing_was */
size_t rec_state_size(void) { return debug_state_size(1) + 8 + video_wide_state_size() + debug_hooks_size(); }
void rec_state_save(uint8_t *p) {
    debug_state_write(p, 1); p += debug_state_size(1);
    memcpy(p, MEM_MAGIC, 8); p += 8;
    video_wide_state_save(p); p += video_wide_state_size();
    debug_hooks_save(p);
}
int rec_state_load(const uint8_t *p, size_t n) {
    size_t b = debug_state_size(1);
    if (n != b && (n < b + 8 || memcmp(p + b, MEM_MAGIC, 6))) return -1;
    if (debug_state_read(p, b, 1)) return -1;
    size_t w = video_wide_state_size(), cut = video_wide_state_cut();
    if (n == rec_state_size() - cut - 1 && !memcmp(p + b, MEM_MAGIC1, 8)) {
        video_wide_state_load(p + b + 8, 1);
        debug_hooks_load(p + b + 8 + w - cut, 1);
        return 0;
    }
    if (n != rec_state_size() || memcmp(p + b, MEM_MAGIC, 8)) {     /* grabación vieja o de otra versión del port */
        debug_hooks_reset(); video_wide_reset();
        return 0;
    }
    video_wide_state_load(p + b + 8, 0);
    debug_hooks_load(p + b + 8 + w, 0);
    return 0;
}

static void snap_take(snap_t *s) {
    if (!s->st) s->st = malloc(rec_state_size());
    if (!s->st) return;
    rec_state_save(s->st);
    s->pos = in_pos; s->left = in_left;
    memcpy(s->rec, in_rec, REC_SIZE);
}
static void snap_put(const snap_t *s) {
    rec_state_load(s->st, rec_state_size());
    in_pos = s->pos; in_left = s->left;
    memcpy(in_rec, s->rec, REC_SIZE);
}
static void snaps_free(void) {
    for (unsigned i = 0; i < nkeys; i++) free(keys[i].st);
    free(keys);
    keys = NULL; nkeys = capkeys = 0;
    for (int i = 0; i < PLAY_KEY; i++) { free(seg[i].st); seg[i].st = NULL; }
    seg_key = -1;
}

unsigned rec_frames(void) { return nframes; }

static void put32(uint8_t *p, uint32_t v) { for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i)); }
static uint32_t get32(const uint8_t *p) { return p[0] | p[1] << 8 | p[2] << 16 | (uint32_t)p[3] << 24; }

static void current(uint8_t *r) {
    r[0] = board.in_system; r[1] = board.in_p1; r[2] = board.in_p2;
    r[3] = board.dsw1; r[4] = board.dsw2;
    r[5] = (uint8_t)((dbg.inf_lives ? 1 : 0) | (dbg.freeze_time ? 2 : 0) | (dbg.god ? 4 : 0) |
                     (cpu_cycles_frame > CYCLES_PER_FRAME ? 8 : 0) | (wide_objects ? 16 : 0) |
                     (wide_objects && wide_fix ? 32 : 0) | (dbg.free_cam ? 64 : 0) | (wide_edges ? 128 : 0));
    r[6] = (uint8_t)(int8_t)dbg.weapon_req;
    r[7] = (uint8_t)(int8_t)dbg.diamond_req;
    r[8] = (uint8_t)dbg.start_level;
    r[9] = (uint8_t)((wide_edges > 1 ? 1 : 0) | (wide_edges > 2 ? 2 : 0) | (wide_edges > 3 ? 4 : 0));
}

static void apply(const uint8_t *r) {
    board.in_system = r[0]; board.in_p1 = r[1]; board.in_p2 = r[2];
    board.dsw1 = r[3]; board.dsw2 = r[4];
    dbg.inf_lives = r[5] & 1; dbg.freeze_time = (r[5] >> 1) & 1; dbg.god = (r[5] >> 2) & 1;
    cpu_cycles_frame = r[5] & 8 ? 2 * CYCLES_PER_FRAME : CYCLES_PER_FRAME;
    wide_objects = (r[5] >> 4) & 1;
    wide_fix = (r[5] >> 5) & 1;
    dbg.free_cam = (r[5] >> 6) & 1;
    wide_edges = !(r[5] & 128) ? 0 : !(r[9] & 1) ? 1 : r[9] & 4 ? 4 : r[9] & 2 ? 3 : 2;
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

/* Cabecera: 0 si vale; *meta_at = dónde está la ficha (0 si no tiene) y
   *state_at = dónde empieza la foto de la placa */
static int head_ok(const uint8_t *h, size_t len, size_t *meta_at, size_t *state_at) {
    if (len < HEAD) return -1;
    if (!memcmp(h, MAGIC, 8)) { *meta_at = HEAD; *state_at = HEAD + META_SIZE; }
    else if (!memcmp(h, MAGIC1, 8)) { *meta_at = 0; *state_at = HEAD; }
    else return -1;
    return 0;
}

static void write_meta(void) {
    char m[META_SIZE] = { 0 };
    int n = snprintf(m, sizeof m, "%s", meta_start);
    if (n < 0 || n >= (int)sizeof m) n = (int)strlen(m);
    const char *t[] = { "vidas", "tiempo", "dios", "arma", "nivel", "diamantes", "camara_libre" };
    const unsigned b[] = { S_LIVES, S_TIME, S_GOD, S_WEAPON, S_LEVEL, S_DIAMONDS, S_FREECAM };
    char tr[96] = "";
    for (int i = 0; i < 7; i++)
        if (sum_flags & b[i]) snprintf(tr + strlen(tr), sizeof tr - strlen(tr), "%s%s", tr[0] ? "," : "", t[i]);
    n += snprintf(m + n, sizeof m - (size_t)n, "frames=%u\ntrucos=%s\nprocesador_rapido=%d\n",
                  nframes, tr[0] ? tr : "no", sum_flags & S_FAST ? 1 : 0);
    if (sum_level && n < (int)sizeof m)
        n += snprintf(m + n, sizeof m - (size_t)n, "nivel_max=%u\npuntos=%lu\n", sum_level, sum_score);
    fseek(out, HEAD, SEEK_SET);
    fwrite(m, 1, META_SIZE, out);
}

/* Al grabar: lo que va al resumen */
static void summary_frame(const uint8_t *r) {
    sum_flags |= r[5] & 15;                     /* vidas, tiempo, dios, rápido: los mismos bits */
    if (r[5] & 64) sum_flags |= S_FREECAM;
    if ((int8_t)r[6] >= 0) sum_flags |= S_WEAPON;
    if ((int8_t)r[7] != 0) sum_flags |= S_DIAMONDS;
    const uint8_t *ram = board.ram;
    if (version_is_gng()) {
        unsigned mode = ram[0x02];
        if (mode == 2 && sum_mode != 2 && r[8]) sum_flags |= S_LEVEL;   /* partida con nivel elegido */
        sum_mode = mode;
        if (mode == 2 && ram[0x28]) {
            if ((unsigned)ram[0x72] + 1 > sum_level) sum_level = ram[0x72] + 1u;
            unsigned long s = 0;                /* puntos: 8 cifras BCD en $68-$6b */
            for (int i = 0; i < 4; i++) s = s * 100 + (ram[0x68 + i] >> 4) * 10 + (ram[0x68 + i] & 15);
            if (s > sum_score) sum_score = s;
        }
    } else if (r[8]) sum_flags |= S_LEVEL;      /* Diamond Run: escena elegida */
}

int rec_start(const char *path, const char *meta) {
    if (rec_mode == REC_PLAYING) play_stop();
    if (rec_mode == REC_RECORDING) rec_stop();
    size_t n = rec_state_size();
    uint8_t *st = malloc(n);
    if (!st) return -1;
    rec_state_save(st);
    rec_state_load(st, n);         /* igual que al reproducir */
    out = fopen(path, "wb");
    if (!out) { free(st); return -1; }
    uint8_t h[HEAD] = { 0 };
    memcpy(h, MAGIC, 8);
    snprintf((char *)h + 8, 24, "%s", PORT_VERSION);
    snprintf((char *)h + 32, 16, "%s", version_cur()->id);
    put32(h + 48, 0);
    put32(h + 52, (uint32_t)n);
    fwrite(h, 1, HEAD, out);
    snprintf(meta_start, sizeof meta_start, "%s", meta ? meta : "");
    sum_flags = sum_level = 0; sum_score = 0; sum_mode = board.ram[0x02];
    run_n = nframes = 0;
    write_meta();                       /* (se rehace al parar, con el resumen) */
    fseek(out, HEAD + META_SIZE, SEEK_SET);
    fwrite(st, 1, n, out);
    free(st);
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
    write_meta();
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
    size_t ma, sa;
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    int ok = fread(h, 1, HEAD, f) == HEAD && !head_ok(h, HEAD, &ma, &sa);
    fclose(f);
    if (!ok) return -1;
    snprintf(id, (size_t)n, "%.15s", (char *)h + 32);
    return 0;
}

int rec_read_meta(const char *path, char *buf, int n) {
    uint8_t h[HEAD + META_SIZE];
    size_t ma, sa;
    buf[0] = 0;
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    size_t got = fread(h, 1, sizeof h, f);
    fclose(f);
    if (head_ok(h, got, &ma, &sa)) return -1;
    if (ma && got >= ma + META_SIZE) snprintf(buf, (size_t)n, "%.*s", META_SIZE, (char *)h + ma);
    return 0;
}

int meta_get(const char *meta, const char *key, char *out, int n) {
    size_t k = strlen(key);
    for (const char *p = meta; p && *p; p = strchr(p, '\n'), p = p ? p + 1 : NULL)
        if (!strncmp(p, key, k) && p[k] == '=') {
            const char *e = strchr(p + k + 1, '\n');
            int len = e ? (int)(e - (p + k + 1)) : (int)strlen(p + k + 1);
            snprintf(out, (size_t)n, "%.*s", len, p + k + 1);
            return 0;
        }
    out[0] = 0;
    return -1;
}

int play_start(const char *path) {
    if (rec_mode == REC_RECORDING) rec_stop();
    if (rec_mode == REC_PLAYING) play_stop();
    size_t len;
    uint8_t *b = read_all(path, &len);
    if (!b) return -1;
    size_t ma, sa;
    if (head_ok(b, len, &ma, &sa)) { free(b); return -1; }
    size_t n = get32(b + 52);
    if (sa + n > len) { free(b); return -1; }
    int32_t cyc = cpu_cycles_frame;
    if (rec_state_load(b + sa, n)) { free(b); return -2; }     /* foto de otra versión del port */
    saved_cycles = cyc;
    in_buf = b; in_len = len; in_pos = sa + n; in_left = 0;
    in_total = 0;               /* contando (por si se cortó al grabar y la cabecera dice 0) */
    for (size_t p = in_pos; p + 2 + REC_SIZE <= len; p += 2 + REC_SIZE) in_total += b[p] | b[p + 1] << 8;
    nframes = 0;
    rec_mode = REC_PLAYING;
    return 0;
}

void play_stop(void) {
    if (rec_mode != REC_PLAYING) return;
    snaps_free();
    free(in_buf);
    in_buf = NULL;
    cpu_cycles_frame = saved_cycles;
    wide_edges = 4;
    rec_mode = REC_IDLE;
}

int rec_frame(void) {
    if (rec_mode == REC_RECORDING) {
        uint8_t r[REC_SIZE];
        current(r);
        summary_frame(r);
        if (run_n && (run_n == 0xFFFF || memcmp(r, run_rec, REC_SIZE))) flush_run();
        if (!run_n) memcpy(run_rec, r, REC_SIZE);
        run_n++;
        nframes++;
        return 1;
    }
    if (rec_mode == REC_PLAYING) {
        if (nframes % PLAY_KEY == 0 && nframes / PLAY_KEY == nkeys) {      /* foto */
            if (nkeys == capkeys) {
                unsigned c = capkeys ? capkeys * 2 : 64;
                snap_t *k = realloc(keys, c * sizeof *k);
                if (k) { memset(k + capkeys, 0, (c - capkeys) * sizeof *k); keys = k; capkeys = c; }
            }
            if (nkeys < capkeys) { snap_take(&keys[nkeys]); if (keys[nkeys].st) nkeys++; }
        }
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

unsigned play_total(void) { return in_total; }

/* Un frame sin enseñarlo ni que suene */
static void silent_frame(void) {
    static int16_t snd[4096];
    if (!rec_frame()) return;
    board_frame();
    debug_after_frame();
    while (sound_fetch(snd, 2048) == 2048) {}
}

void play_seek(unsigned target) {
    if (rec_mode != REC_PLAYING) return;
    if (in_total && target >= in_total) target = in_total - 1;
    if (target >= nframes) {                    /* hacia delante: emular hasta allí */
        while (rec_mode == REC_PLAYING && nframes < target) silent_frame();
        return;
    }
    unsigned k = target / PLAY_KEY;
    if (k >= nkeys) return;                     /* (no pasa: se ha visto ya) */
    if (seg_key != (int)k) {                    /* recalcular el tramo guardando cada frame */
        snap_put(&keys[k]);
        nframes = k * PLAY_KEY;
        /* (sin pasar del último frame: si no, la reproducción se acaba) */
        for (int i = 0; i < PLAY_KEY && k * PLAY_KEY + i < in_total && rec_mode == REC_PLAYING; i++) {
            snap_take(&seg[i]);
            if (!seg[i].st) break;
            if (k * PLAY_KEY + i + 1 < in_total) silent_frame();
        }
        if (rec_mode != REC_PLAYING) return;
        seg_key = (int)k;
    }
    snap_put(&seg[target - k * PLAY_KEY]);
    nframes = target;
}
