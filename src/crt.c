/*
 * crt.c - Efecto de monitor CRT, hecho en la CPU.
 *
 * Toma la imagen de la placa (256x224, o 342x224 en 16:9) y genera otra
 * grande, ya con la proporción de pantalla, en la que cada línea de la placa
 * es un haz de electrones: más grueso cuanto más brillante (scanlines
 * variables), con la máscara de ranura de los monitores de recreativa, un
 * poco de resplandor y, si se quiere, la pantalla abombada.
 *
 * Todo lo que no cambia de un frame a otro (de qué punto de la imagen sale
 * cada píxel, la máscara, el viñeteado) va en tablas que se calculan solo
 * cuando cambia el tamaño.
 */
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <unistd.h>

#include "crt.h"

/* Ajustes del aspecto (los de un monitor de recreativa de los 80) */
/* Por nivel: [0] no, [1] suave/baja, [2] fuerte/media, [3] alta */
/* scanlines: grosor del haz en negro y con el brillo al máximo (en líneas) */
static const float beam_min[3] = { 0.60f, 0.24f, 0.17f }, beam_max[3] = { 0.80f, 0.44f, 0.36f };
/* CRT: lo que deja pasar la máscara en los otros dos colores, y resplandor */
static const float mask_dark[3] = { 1.00f, 0.80f, 0.62f }, glow_k[3] = { 0.0f, 0.06f, 0.10f };
/* curvatura */
static const float curve_x[4] = { 0, 0.015f, 0.028f, 0.045f }, curve_y[4] = { 0, 0.022f, 0.040f, 0.065f };
#define CORNER      0.035f  /* radio de las esquinas (fracción de la altura) */

static int cw, ch, csw, csh, ccurve, cscan = -1, ccrt; /* para qué están hechas las tablas */
static float GLOW;
typedef struct {
    int32_t a;            /* índice y0 * sw + x0 en la imagen de la placa (y0 puede ser -1) */
    int32_t g;            /* píxel más cercano, para el resplandor */
    uint8_t tx;           /* posición entre x0 y x0+1 (0..255), ya suavizada */
    uint8_t d0, d1;       /* distancia a las líneas y0 e y0+1 (0..64) */
    uint8_t flags;        /* 1: hay x0+1; 2: hay línea y0; 4: hay línea y0+1; 0x80: fuera */
} sample_t;
static sample_t *smp;
static uint8_t *shade;                   /* viñeteado y máscara de cada píxel, 0..255 por canal */
static float to_lin[256];
static uint8_t to_srgb[4096];
static float beam[17][65];               /* peso del haz [brillo][distancia] */
static float *lin, *glow, *tmp;                /* la imagen de la placa en luz lineal, y difuminada */

static void tables_once(void) {
    static int done;
    if (done) return;
    done = 1;
    for (int i = 0; i < 256; i++) to_lin[i] = powf(i / 255.0f, 2.2f);
    for (int i = 0; i < 4096; i++) to_srgb[i] = (uint8_t)(powf(i / 4095.0f, 1 / 2.2f) * 255.0f + 0.5f);
}

/* Haz de cada línea según el nivel de scanlines; devuelve cuánta luz deja
   de media (para compensar el brillo) */
static float beam_table(int scan) {
    float avg = 0;
    for (int b = 0; b <= 16; b++) {
        float sigma = beam_min[scan] + (beam_max[scan] - beam_min[scan]) * sqrtf(b / 16.0f);
        for (int d = 0; d <= 64; d++) {
            float x = d / 64.0f;                    /* 0..1 línea de distancia */
            beam[b][d] = expf(-0.5f * (x / sigma) * (x / sigma));
        }
    }
    /* luz media de un gris medio: suma de las dos líneas vecinas en toda la altura */
    for (int t = 0; t <= 64; t++) avg += beam[8][t] + beam[8][64 - t];
    avg /= 65;
    /* sin scanlines el haz es tan ancho que las dos líneas se suman: normalizar */
    return avg;
}

static void build(int w, int h, int sw, int sh, int scan, int crt, int curve) {
    free(smp); free(shade); free(lin); free(glow); free(tmp);
    smp = malloc(sizeof *smp * (size_t)w * h);
    shade = malloc((size_t)w * h * 3);
    lin = malloc(sizeof *lin * (size_t)sw * sh * 3);
    glow = malloc(sizeof *glow * (size_t)sw * sh * 3);
    tmp = malloc(sizeof *tmp * (size_t)sw * sh * 3);
    cw = w; ch = h; csw = sw; csh = sh; ccurve = curve; cscan = scan; ccrt = crt;
    float light = beam_table(scan);
    float md = mask_dark[crt];
    float mask_avg = crt ? (1 + 2 * md) / 3 * (1 - (1 - 0.78f) / 4) : 1;
    float BOOST = 0.92f / (light * mask_avg);   /* que el brillo medio quede igual */
    if (!crt && !scan) BOOST = 1 / light;
    GLOW = glow_k[crt];
    float CURVE_X = curve_x[curve], CURVE_Y = curve_y[curve];
    float aspect = (float)w / h;
    /* triadas de la máscara: 3 píxeles de ancho; ranuras que se desplazan
       media altura en columnas alternas, con una altura que depende de la escala */
    int slot = h / sh >= 4 ? 4 : 3;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            size_t i = (size_t)y * w + x;
            float u = (x + 0.5f) / w * 2 - 1, v = (y + 0.5f) / h * 2 - 1;
            if (curve) {                             /* barril */
                float u2 = u * (1 + CURVE_X * v * v), v2 = v * (1 + CURVE_Y * u * u);
                u = u2; v = v2;
            }
            float vig = 1;
            int out = u < -1 || u > 1 || v < -1 || v > 1;
            if (!out && curve) {
                /* esquinas redondeadas y algo más oscuras */
                float cx = (1 - fabsf(u)) * aspect, cy = 1 - fabsf(v), r = CORNER * 2;
                if (cx < r && cy < r) {
                    float dx = r - cx, dy = r - cy;
                    if (dx * dx + dy * dy > r * r) out = 1;
                }
                vig = (1 - 0.18f * u * u) * (1 - 0.22f * v * v);
                float edge = fminf(cx, cy) / 0.012f;  /* borde suave */
                if (edge < 1) vig *= edge;
            }
            if (out) { smp[i].flags = 0x80; shade[i * 3] = shade[i * 3 + 1] = shade[i * 3 + 2] = 0; continue; }
            {
                float fx = (u + 1) / 2 * sw - 0.5f, fy = (v + 1) / 2 * sh - 0.5f;
                int x0 = (int)floorf(fx), y0 = (int)floorf(fy);
                float tx = fx - x0, ty = fy - y0;
                /* más nítido que lineal: la transición ocupa solo la mitad central */
                tx = (tx - 0.5f) * 2.0f + 0.5f;
                tx = tx < 0 ? 0 : tx > 1 ? 1 : tx;
                tx = tx * tx * (3 - 2 * tx);
                sample_t *q = &smp[i];
                q->flags = 0;
                int xa = x0;
                if (xa < 0) { xa = 0; tx = 0; }
                if (xa + 1 < sw) q->flags |= 1; else tx = 0;
                if (y0 >= 0 && y0 < sh) q->flags |= 2;
                if (y0 + 1 >= 0 && y0 + 1 < sh) q->flags |= 4;
                q->a = y0 * sw + xa;
                q->tx = (uint8_t)(tx * 255 + 0.5f);
                q->d0 = (uint8_t)(ty * 64 + 0.5f);
                q->d1 = (uint8_t)((1 - ty) * 64 + 0.5f);
                int gx = (int)(fx + 0.5f), gy = (int)(fy + 0.5f);
                gx = gx < 0 ? 0 : gx >= sw ? sw - 1 : gx;
                gy = gy < 0 ? 0 : gy >= sh ? sh - 1 : gy;
                q->g = gy * sw + gx;
            }
            int col = x / 3, ph = x % 3;
            int lit = ((y + (col & 1) * (slot / 2 + 1)) % (slot + 1)) != slot;  /* raya horizontal de la ranura */
            for (int c = 0; c < 3; c++) {
                float m = (c == ph || !crt) ? 1.0f : md;
                if (!lit && crt) m *= 0.78f;
                float s = m * vig * BOOST;
                shade[i * 3 + c] = (uint8_t)(s > 2.0f ? 255 : s * 127.5f);   /* hasta x2 */
            }
        }
}

/* ---- el trabajo de cada frame, repartido en hilos por franjas de filas ---- */

typedef struct { uint32_t *dst; int w, h, sw; } job_t;
typedef struct { const job_t *job; int y0, y1; } part_t;

static void rows(const job_t *j, int ya, int yb) {
    const int w = j->w, sw = j->sw;
    for (int y = ya; y < yb; y++)
        for (int x = 0; x < w; x++) {
            size_t i = (size_t)y * w + x;
            const sample_t *q = &smp[i];
            if (q->flags & 0x80) { j->dst[i] = 0; continue; }   /* fuera de la pantalla */
            float tx = q->tx / 255.0f, acc0 = 0, acc1 = 0, acc2 = 0;
            for (int k = 0; k < 2; k++) {
                if (!(q->flags & (2 << k))) continue;
                const float *a = lin + (ptrdiff_t)(q->a + k * sw) * 3;
                const float *b = (q->flags & 1) ? a + 3 : a;
                float c0 = a[0] + (b[0] - a[0]) * tx, c1 = a[1] + (b[1] - a[1]) * tx, c2 = a[2] + (b[2] - a[2]) * tx;
                int bi = (int)((c0 + c1 + c2) * (16.0f / 3) + 0.5f);
                float wgt = beam[bi > 16 ? 16 : bi][k ? q->d1 : q->d0];
                acc0 += c0 * wgt; acc1 += c1 * wgt; acc2 += c2 * wgt;
            }
            const float *g = glow + (size_t)q->g * 3;
            const uint8_t *m = shade + i * 3;
            int r = (int)((acc0 + g[0] * GLOW) * m[0] * (4095.0f / 127.5f));
            int gg = (int)((acc1 + g[1] * GLOW) * m[1] * (4095.0f / 127.5f));
            int b = (int)((acc2 + g[2] * GLOW) * m[2] * (4095.0f / 127.5f));
            r = r > 4095 ? 4095 : r; gg = gg > 4095 ? 4095 : gg; b = b > 4095 ? 4095 : b;
            j->dst[i] = (uint32_t)to_srgb[r] << 16 | (uint32_t)to_srgb[gg] << 8 | to_srgb[b];
        }
}

static void *part_main(void *arg) {
    const part_t *p = arg;
    rows(p->job, p->y0, p->y1);
    return NULL;
}

static void run_rows(const job_t *j) {
    static int nthreads;
    if (!nthreads) {
        long n = sysconf(_SC_NPROCESSORS_ONLN);
        nthreads = n < 1 ? 1 : n > 8 ? 8 : (int)n;
    }
    pthread_t th[8];
    part_t parts[8];
    int started = 0;
    for (int t = 0; t < nthreads; t++) {
        parts[t] = (part_t){ j, j->h * t / nthreads, j->h * (t + 1) / nthreads };
        if (t == nthreads - 1 || pthread_create(&th[t], NULL, part_main, &parts[t])) {
            rows(j, parts[t].y0, j->h);             /* la última franja (o si falla un hilo) aquí */
            break;
        }
        started++;
    }
    for (int t = 0; t < started; t++) pthread_join(th[t], NULL);
}

void crt_render(const uint32_t *src, int sw, int sh, uint32_t *dst, int w, int h,
                int scan, int crt, int curvature) {
    tables_once();
    scan = scan < 0 ? 0 : scan > 2 ? 2 : scan;
    crt = crt < 0 ? 0 : crt > 2 ? 2 : crt;
    curvature = curvature < 0 ? 0 : curvature > 3 ? 3 : curvature;
    if (w != cw || h != ch || sw != csw || sh != csh || curvature != ccurve || scan != cscan || crt != ccrt)
        build(w, h, sw, sh, scan, crt, curvature);

    /* imagen de la placa en luz lineal y una copia difuminada (resplandor) */
    for (int i = 0; i < sw * sh; i++) {
        uint32_t c = src[i];
        lin[i * 3] = to_lin[c >> 16 & 255];
        lin[i * 3 + 1] = to_lin[c >> 8 & 255];
        lin[i * 3 + 2] = to_lin[c & 255];
    }
    /* difuminado 5x3 en dos pasadas (horizontal y vertical) */
    for (int y = 0; y < sh; y++)
        for (int x = 0; x < sw; x++)
            for (int c = 0; c < 3; c++) {
                float t = 0; int n = 0;
                for (int dx = -2; dx <= 2; dx++) {
                    int xx = x + dx;
                    if (xx >= 0 && xx < sw) { t += lin[((size_t)y * sw + xx) * 3 + c]; n++; }
                }
                tmp[((size_t)y * sw + x) * 3 + c] = t / n;
            }
    for (int y = 0; y < sh; y++)
        for (int x = 0; x < sw; x++)
            for (int c = 0; c < 3; c++) {
                float t = 0; int n = 0;
                for (int dy = -1; dy <= 1; dy++) {
                    int yy = y + dy;
                    if (yy >= 0 && yy < sh) { t += tmp[((size_t)yy * sw + x) * 3 + c]; n++; }
                }
                glow[((size_t)y * sw + x) * 3 + c] = t / n;
            }

    job_t job = { dst, w, h, sw };
    run_rows(&job);
}
