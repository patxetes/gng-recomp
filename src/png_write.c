/*
 * png_write.c - Escritor de PNG mínimo para las capturas de pantalla.
 *
 * Sin zlib: deflate propio con códigos de Huffman fijos y búsqueda de
 * repeticiones sencilla. Una imagen del juego tiene pocos colores, así que se
 * guarda con paleta (1 byte por píxel) si caben en 256; si no, en RGB.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "png.h"

/* ---- salida de bits (deflate va del bit bajo al alto) ---- */
typedef struct { uint8_t *p; size_t n, cap; uint32_t bits; int nb; } bw_t;

static void put_byte(bw_t *w, uint8_t b) {
    if (w->n == w->cap) { w->cap = w->cap ? w->cap * 2 : 65536; w->p = realloc(w->p, w->cap); }
    w->p[w->n++] = b;
}
static void put_bits(bw_t *w, uint32_t v, int n) {       /* v con el primer bit abajo */
    w->bits |= v << w->nb;
    w->nb += n;
    while (w->nb >= 8) { put_byte(w, (uint8_t)w->bits); w->bits >>= 8; w->nb -= 8; }
}
static void put_code(bw_t *w, uint32_t code, int n) {    /* código de Huffman: del bit alto */
    uint32_t r = 0;
    for (int i = 0; i < n; i++) r |= ((code >> i) & 1) << (n - 1 - i);
    put_bits(w, r, n);
}
static void lit(bw_t *w, int v) {
    if (v < 144) put_code(w, 0x30 + v, 8);
    else if (v < 256) put_code(w, 0x190 + v - 144, 9);
    else if (v < 280) put_code(w, v - 256, 7);
    else put_code(w, 0xC0 + v - 280, 8);
}

static const uint16_t len_base[29] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 };
static const uint8_t len_extra[29] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
static const uint16_t dist_base[30] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
static const uint8_t dist_extra[30] = { 0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13 };

static void match(bw_t *w, int len, int dist) {
    int i = 28;
    while (len_base[i] > len) i--;
    lit(w, 257 + i);
    put_bits(w, (uint32_t)(len - len_base[i]), len_extra[i]);
    int d = 29;
    while (dist_base[d] > dist) d--;
    put_code(w, (uint32_t)d, 5);
    put_bits(w, (uint32_t)(dist - dist_base[d]), dist_extra[d]);
}

static uint32_t adler32(const uint8_t *p, size_t n) {
    uint32_t a = 1, b = 0;
    for (size_t i = 0; i < n; i++) { a = (a + p[i]) % 65521; b = (b + a) % 65521; }
    return b << 16 | a;
}

/* zlib con un solo bloque de Huffman fijo */
static uint8_t *zlib_compress(const uint8_t *src, size_t n, size_t *out_n) {
    bw_t w = { 0 };
    put_byte(&w, 0x78); put_byte(&w, 0x01);
    put_bits(&w, 1, 1);             /* último bloque */
    put_bits(&w, 1, 2);             /* Huffman fijo */
    enum { HB = 15, WIN = 32768 };
    int *head = malloc(sizeof(int) << HB);
    for (int i = 0; i < 1 << HB; i++) head[i] = -1;
    size_t i = 0;
    while (i < n) {
        int best = 0, bdist = 0;
        if (i + 3 <= n) {
            uint32_t h = ((uint32_t)src[i] << 10 ^ (uint32_t)src[i + 1] << 5 ^ src[i + 2]) & ((1 << HB) - 1);
            int c = head[h];
            head[h] = (int)i;
            if (c >= 0 && i - (size_t)c <= WIN) {
                size_t max = n - i < 258 ? n - i : 258;
                size_t l = 0;
                while (l < max && src[c + l] == src[i + l]) l++;
                if (l >= 3) { best = (int)l; bdist = (int)(i - (size_t)c); }
            }
        }
        if (best) {
            match(&w, best, bdist);
            for (size_t k = 1; k < (size_t)best && i + k + 3 <= n; k++) {
                uint32_t h = ((uint32_t)src[i + k] << 10 ^ (uint32_t)src[i + k + 1] << 5 ^ src[i + k + 2]) & ((1 << HB) - 1);
                head[h] = (int)(i + k);
            }
            i += (size_t)best;
        } else {
            lit(&w, src[i]);
            i++;
        }
    }
    free(head);
    lit(&w, 256);
    if (w.nb) put_bits(&w, 0, 8 - w.nb);
    uint32_t a = adler32(src, n);
    for (int k = 3; k >= 0; k--) put_byte(&w, (uint8_t)(a >> (8 * k)));
    *out_n = w.n;
    return w.p;
}

static uint32_t crc_table[256];
static uint32_t crc(uint32_t c, const uint8_t *p, size_t n) {
    if (!crc_table[1])
        for (uint32_t k = 0; k < 256; k++) {
            uint32_t v = k;
            for (int j = 0; j < 8; j++) v = v & 1 ? 0xEDB88320u ^ (v >> 1) : v >> 1;
            crc_table[k] = v;
        }
    for (size_t i = 0; i < n; i++) c = crc_table[(c ^ p[i]) & 255] ^ (c >> 8);
    return c;
}

static void chunk(FILE *f, const char *type, const uint8_t *data, size_t n) {
    uint8_t h[8] = { (uint8_t)(n >> 24), (uint8_t)(n >> 16), (uint8_t)(n >> 8), (uint8_t)n };
    memcpy(h + 4, type, 4);
    fwrite(h, 1, 8, f);
    if (n) fwrite(data, 1, n, f);
    uint32_t c = crc(0xFFFFFFFFu, h + 4, 4);
    c = crc(c, data, n) ^ 0xFFFFFFFFu;
    uint8_t t[4] = { (uint8_t)(c >> 24), (uint8_t)(c >> 16), (uint8_t)(c >> 8), (uint8_t)c };
    fwrite(t, 1, 4, f);
}

int png_save(const char *path, const uint32_t *px, int w, int h) {
    /* ¿caben los colores en una paleta? */
    uint32_t pal[256];
    int npal = 0;
    for (int i = 0; i < w * h && npal <= 256; i++) {
        uint32_t c = px[i] & 0xFFFFFF;
        int k = 0;
        while (k < npal && pal[k] != c) k++;
        if (k == npal) { if (npal == 256) { npal = 257; break; } pal[npal++] = c; }
    }
    int indexed = npal <= 256;
    int bpp = indexed ? 1 : 3;
    size_t stride = (size_t)w * bpp + 1;
    uint8_t *raw = malloc(stride * (size_t)h);
    if (!raw) return -1;
    int last = 0;
    for (int y = 0; y < h; y++) {
        uint8_t *r = raw + stride * (size_t)y;
        r[0] = 0;                               /* sin filtro */
        for (int x = 0; x < w; x++) {
            uint32_t c = px[y * w + x] & 0xFFFFFF;
            if (indexed) {
                if (pal[last] != c) { last = 0; while (pal[last] != c) last++; }
                r[1 + x] = (uint8_t)last;
            } else {
                r[1 + x * 3] = (uint8_t)(c >> 16); r[2 + x * 3] = (uint8_t)(c >> 8); r[3 + x * 3] = (uint8_t)c;
            }
        }
    }
    size_t zn;
    uint8_t *z = zlib_compress(raw, stride * (size_t)h, &zn);
    free(raw);
    FILE *f = fopen(path, "wb");
    if (!f) { free(z); return -1; }
    fwrite("\x89PNG\r\n\x1a\n", 1, 8, f);
    uint8_t ihdr[13] = { (uint8_t)(w >> 24), (uint8_t)(w >> 16), (uint8_t)(w >> 8), (uint8_t)w,
                         (uint8_t)(h >> 24), (uint8_t)(h >> 16), (uint8_t)(h >> 8), (uint8_t)h,
                         8, (uint8_t)(indexed ? 3 : 2), 0, 0, 0 };
    chunk(f, "IHDR", ihdr, 13);
    if (indexed) {
        uint8_t plte[768];
        for (int k = 0; k < npal; k++) {
            plte[k * 3] = (uint8_t)(pal[k] >> 16); plte[k * 3 + 1] = (uint8_t)(pal[k] >> 8); plte[k * 3 + 2] = (uint8_t)pal[k];
        }
        chunk(f, "PLTE", plte, (size_t)npal * 3);
    }
    chunk(f, "IDAT", z, zn);
    chunk(f, "IEND", NULL, 0);
    free(z);
    return fclose(f) ? -1 : 0;
}
