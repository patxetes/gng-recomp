/*
 * export.c - Exportar una grabación a vídeo.
 *
 * Dos pasadas por la grabación (la reproducción es exacta, así que salen
 * igual): la primera solo guarda el sonido en un WAV temporal; la segunda
 * dibuja cada frame a 1080 líneas y lo pasa por una tubería a ffmpeg, que lo
 * junta con el WAV. Sin ffmpeg instalado, cada frame va a un PNG y el sonido
 * se queda en un WAV, en una carpeta, para montarlo con otro programa.
 *
 * El aspecto y los filtros son los de la ficha de la grabación (los que había
 * al empezar a grabar) o, si no tiene, los que se pasen; con filters = 0 se
 * exporta la imagen limpia de la placa, ampliada sin difuminar.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "export.h"
#include "replay.h"
#include "runtime.h"
#include "debug.h"
#include "sound.h"
#include "video.h"
#include "crt.h"
#include "png.h"
#include "platform.h"
#include "version.h"
#include "port_version.h"

#ifdef _WIN32
#define popen _popen
#define pclose _pclose
#define NULL_DEV "NUL"
#else
#define NULL_DEV "/dev/null"
#endif

#define OUT_H 1080
#define FPS 59.637
#define AUDIO_CHUNK 600     /* frames por llamada en la pasada del sonido */
#define VIDEO_CHUNK 8       /* y en la de la imagen */

enum { E_IDLE, E_AUDIO, E_VIDEO };
static int phase = E_IDLE, ffmpeg_ok;
static char rec_path[700], out_path[700], wav_path[720], png_dir[700], err[160], meta[600];
static export_look_t look;
static int out_w, src_w;
static unsigned total, done;
static FILE *wav, *pipe_out;
static uint32_t *frame_buf;
static uint32_t fb[SCREEN_W * SCREEN_H], wide[WIDE_W * SCREEN_H];
static uint32_t wav_bytes;

const char *export_error(void) { return err; }
int export_busy(void) { return phase != E_IDLE; }
int export_used_ffmpeg(void) { return ffmpeg_ok; }
const char *export_output(void) { return ffmpeg_ok ? out_path : png_dir; }

int export_progress(void) {
    if (!total) return 0;
    /* el sonido es rápido (un 10 %); la imagen, el resto */
    if (phase == E_AUDIO) return (int)(100.0 * done / total);
    return 100 + (int)(900.0 * done / total);
}

int export_have_ffmpeg(void) {
    FILE *p = popen("ffmpeg -version 2>" NULL_DEV, "r");
    if (!p) return 0;
    char line[128];
    int ok = fgets(line, sizeof line, p) && !strncmp(line, "ffmpeg", 6);
    while (fgets(line, sizeof line, p)) {}
    return pclose(p) == 0 && ok;
}

static void wav_header(FILE *f, uint32_t data) {
    uint8_t h[44];
    uint32_t rate = SOUND_RATE, br = rate * 4;
    memcpy(h, "RIFF", 4);
    uint32_t v[] = { 36 + data };
    memcpy(h + 4, v, 4);
    memcpy(h + 8, "WAVEfmt ", 8);
    uint32_t fmt[] = { 16 };
    memcpy(h + 16, fmt, 4);
    uint16_t a[] = { 1, 2 };                        /* PCM, estéreo */
    memcpy(h + 20, a, 4);
    memcpy(h + 24, &rate, 4);
    memcpy(h + 28, &br, 4);
    uint16_t b[] = { 4, 16 };                       /* 4 bytes por muestra, 16 bits */
    memcpy(h + 32, b, 4);
    memcpy(h + 36, "data", 4);
    memcpy(h + 40, &data, 4);
    fseek(f, 0, SEEK_SET);
    fwrite(h, 1, 44, f);
}

static int meta_int(const char *key, int def) {
    char v[32];
    return meta_get(meta, key, v, sizeof v) ? def : atoi(v);
}

/* La imagen de un frame, ya al tamaño del vídeo */
static void build_frame(void) {
    const uint32_t *src = fb;
    video_render(fb);
    if (look.wide) {
        for (int y = 0; y < SCREEN_H; y++)
            memcpy(wide + y * WIDE_W + WIDE_MARGIN, fb + y * SCREEN_W, SCREEN_W * sizeof(uint32_t));
        video_render_margins(wide, 1);
        src = wide;
    }
    if (look.crt || look.curve) {
        crt_render(src, src_w, SCREEN_H, frame_buf, out_w, OUT_H, look.scanlines, look.crt, look.curve);
        return;
    }
    /* sin difuminar; con scanlines, la mitad de abajo de cada línea más oscura
       (lo mismo que en la ventana) */
    int keep = look.scanlines == 1 ? 175 : look.scanlines == 2 ? 95 : 256;
    for (int y = 0; y < OUT_H; y++) {
        int sy = y * SCREEN_H / OUT_H;
        int y0 = sy * OUT_H / SCREEN_H, y1 = (sy + 1) * OUT_H / SCREEN_H;
        int dark = keep < 256 && y >= y1 - (y1 - y0) / 2;
        const uint32_t *row = src + sy * src_w;
        uint32_t *o = frame_buf + (size_t)y * out_w;
        for (int x = 0; x < out_w; x++) {
            uint32_t c = row[x * src_w / out_w];
            if (dark)
                c = (((c >> 16 & 255) * keep >> 8) << 16) | (((c >> 8 & 255) * keep >> 8) << 8) | ((c & 255) * keep >> 8);
            o[x] = c;
        }
    }
}

static void quote(char *dst, size_t n, const char *s) {     /* para la orden de ffmpeg */
    snprintf(dst, n, "\"%s\"", s);
}

static void finish(int ok) {
    if (wav) { fclose(wav); wav = NULL; }
    if (pipe_out) { int r = pclose(pipe_out); pipe_out = NULL; if (ok && r) { ok = 0; snprintf(err, sizeof err, "ffmpeg"); } }
    if (ffmpeg_ok) remove(wav_path);
    free(frame_buf);
    frame_buf = NULL;
    play_stop();
    phase = E_IDLE;
    (void)ok;
}

int export_start(const char *rec, const char *out, int filters, const export_look_t *fallback) {
    err[0] = 0;
    if (phase != E_IDLE) return -1;
    if (strchr(rec, '"') || strchr(out, '"')) { snprintf(err, sizeof err, "ruta con comillas"); return -1; }
    snprintf(rec_path, sizeof rec_path, "%s", rec);
    snprintf(out_path, sizeof out_path, "%s", out);
    rec_read_meta(rec, meta, sizeof meta);
    look = *fallback;
    if (meta[0]) {                              /* lo que había al empezar a grabar */
        char v[16];
        if (!meta_get(meta, "formato", v, sizeof v)) look.wide = !strcmp(v, "16:9");
        if (!meta_get(meta, "aspecto", v, sizeof v)) look.aspect43 = !strcmp(v, "4:3");
        look.wide_original = meta_int("margenes_placa", look.wide_original);
        look.scanlines = meta_int("scanlines", look.scanlines);
        look.crt = meta_int("crt", look.crt);
        look.curve = meta_int("curvatura", look.curve);
    }
    if (!filters) look.scanlines = look.crt = look.curve = 0;
    src_w = look.wide ? WIDE_W : SCREEN_W;
    double aspect = (look.aspect43 ? 4.0 / 3.0 : (double)SCREEN_W / SCREEN_H) * src_w / SCREEN_W;
    out_w = ((int)(OUT_H * aspect + 0.5) + 1) & ~1;     /* par (lo pide H.264) */
    if (out_w > 1910 && out_w < 1930) out_w = 1920;     /* 16:9 de arcade: 1080p estándar (0,2 %) */
    frame_buf = malloc(sizeof *frame_buf * (size_t)out_w * OUT_H);
    if (!frame_buf) { snprintf(err, sizeof err, "memoria"); return -1; }
    ffmpeg_ok = export_have_ffmpeg();
    snprintf(png_dir, sizeof png_dir, "%s", out);
    char *dot = strrchr(png_dir, '.');
    if (dot && !strchr(dot, PLAT_SEP)) *dot = 0;
    if (ffmpeg_ok) snprintf(wav_path, sizeof wav_path, "%s.wav.tmp", out);
    else {
        if (!plat_is_dir(png_dir)) plat_mkdir(png_dir);
        snprintf(wav_path, sizeof wav_path, "%s%csonido.wav", png_dir, PLAT_SEP);
    }
    wav = fopen(wav_path, "wb");
    if (!wav) { snprintf(err, sizeof err, "%.150s", wav_path); finish(0); return -1; }
    wav_bytes = 0;
    wav_header(wav, 0);
    if (play_start(rec)) { snprintf(err, sizeof err, "grabación"); finish(0); return -1; }
    total = play_total();
    done = 0;
    phase = E_AUDIO;
    return 0;
}

static int start_video(void) {
    wav_header(wav, wav_bytes);
    fclose(wav);
    wav = NULL;
    play_stop();
    if (play_start(rec_path)) { snprintf(err, sizeof err, "grabación"); return -1; }
    done = 0;
    phase = E_VIDEO;
    if (!ffmpeg_ok) return 0;
    /* título y comentario del vídeo, de la ficha */
    char fecha[32], trucos[64], nivel[8], puntos[16], title[160], comment[240];
    meta_get(meta, "fecha", fecha, sizeof fecha);
    if (meta_get(meta, "trucos", trucos, sizeof trucos)) snprintf(trucos, sizeof trucos, "?");
    meta_get(meta, "nivel_max", nivel, sizeof nivel);
    meta_get(meta, "puntos", puntos, sizeof puntos);
    snprintf(title, sizeof title, "Ghosts'n Goblins (%s) %s", version_cur()->id, fecha);
    if (meta[0])
        snprintf(comment, sizeof comment, "gng-recomp %s. nivel %s, puntos %s, trucos: %s",
                 PORT_VERSION, nivel[0] ? nivel : "-", puntos[0] ? puntos : "-", trucos);
    else snprintf(comment, sizeof comment, "gng-recomp %s", PORT_VERSION);
    for (char *q = title; *q; q++) if (*q == '"') *q = '\'';
    for (char *q = comment; *q; q++) if (*q == '"') *q = '\'';
    char qw[740], qo[720], cmd[2400];
    quote(qw, sizeof qw, wav_path);
    quote(qo, sizeof qo, out_path);
    snprintf(cmd, sizeof cmd,
             "ffmpeg -y -loglevel error -f rawvideo -pix_fmt bgr0 -s %dx%d -r %.3f -i - -i %s "
             "%s -pix_fmt yuv420p -c:a aac -b:a 192k -shortest "
             "-metadata title=\"%s\" -metadata comment=\"%s\" %s",
             out_w, OUT_H, FPS, qw, getenv("GNG_X264") ? getenv("GNG_X264") : "-c:v libx264 -preset veryfast -crf 22",
             title, comment, qo);
#ifdef _WIN32
    pipe_out = popen(cmd, "wb");
#else
    pipe_out = popen(cmd, "w");
#endif
    if (!pipe_out) { snprintf(err, sizeof err, "ffmpeg"); return -1; }
    return 0;
}

int export_step(void) {
    static int16_t snd[2 * 2048];
    if (phase == E_IDLE) return 0;
    if (phase == E_AUDIO) {
        for (int i = 0; i < AUDIO_CHUNK && done < total; i++, done++) {
            if (!rec_frame()) { done = total; break; }
            board_frame();
            debug_after_frame();
            int n;
            while ((n = sound_fetch(snd, 2048)) > 0) {
                fwrite(snd, sizeof(int16_t), (size_t)n * 2, wav);
                wav_bytes += (uint32_t)n * 4;
                if (n < 2048) break;
            }
        }
        if (done >= total && start_video()) { finish(0); return -1; }
        return 1;
    }
    for (int i = 0; i < VIDEO_CHUNK && done < total; i++, done++) {
        if (!rec_frame()) { done = total; break; }
        board_frame();
        debug_after_frame();
        while (sound_fetch(snd, 2048) == 2048) {}
        build_frame();
        if (ffmpeg_ok) {
            if (fwrite(frame_buf, sizeof *frame_buf * (size_t)out_w, OUT_H, pipe_out) != OUT_H) {
                snprintf(err, sizeof err, "ffmpeg");
                finish(0);
                return -1;
            }
        } else {
            char p[760];
            snprintf(p, sizeof p, "%s%cf%06u.png", png_dir, PLAT_SEP, done);
            if (png_save(p, frame_buf, out_w, OUT_H)) { snprintf(err, sizeof err, "%.150s", p); finish(0); return -1; }
        }
    }
    if (done < total) return 1;
    finish(1);
    return err[0] ? -1 : 0;
}

void export_cancel(void) {
    if (phase == E_IDLE) return;
    finish(0);
    remove(out_path);
}
