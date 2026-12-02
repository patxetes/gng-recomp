/*
 * png.c - Lector de PNG mínimo para la pantalla de carga personalizada.
 *
 * Sin dependencias: trae su propio descompresor (inflate, RFC 1951) y
 * entiende los PNG normales: gris, gris con alfa, RGB, RGBA y paleta, de
 * 1 a 16 bits, sin entrelazar. El alfa se mezcla sobre negro.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "png.h"

/* ---- inflate ---- */

typedef struct {
    const uint8_t *in;
    size_t len, pos;
    uint32_t bits;
    int nbits;
    uint8_t *out;
    size_t olen, ocap;
    int error;
} inflate_t;

static int getbit(inflate_t *z) {
    if (!z->nbits) {
        if (z->pos >= z->len) { z->error = 1; return 0; }
        z->bits = z->in[z->pos++];
        z->nbits = 8;
    }
    int b = z->bits & 1;
    z->bits >>= 1;
    z->nbits--;
    return b;
}

static int getbits(inflate_t *z, int n) {
    int v = 0;
    for (int i = 0; i < n; i++) v |= getbit(z) << i;
    return v;
}

typedef struct { uint16_t count[16], symbol[320]; } huff_t;

static void huff_build(huff_t *h, const uint8_t *lengths, int n) {
    uint16_t offs[16];
    memset(h->count, 0, sizeof h->count);
    for (int i = 0; i < n; i++) h->count[lengths[i]]++;
    h->count[0] = 0;
    offs[1] = 0;
    for (int i = 1; i < 15; i++) offs[i + 1] = offs[i] + h->count[i];
    for (int i = 0; i < n; i++) if (lengths[i]) h->symbol[offs[lengths[i]]++] = (uint16_t)i;
}

static int huff_decode(inflate_t *z, const huff_t *h) {
    int code = 0, first = 0, index = 0;
    for (int len = 1; len < 16; len++) {
        code |= getbit(z);
        int count = h->count[len];
        if (code - count < first) return h->symbol[index + (code - first)];
        index += count;
        first = (first + count) << 1;
        code <<= 1;
        if (z->error) return -1;
    }
    z->error = 1;
    return -1;
}

static void put(inflate_t *z, uint8_t b) {
    if (z->olen == z->ocap) {
        z->ocap = z->ocap ? z->ocap * 2 : 65536;
        uint8_t *p = realloc(z->out, z->ocap);
        if (!p) { z->error = 1; return; }
        z->out = p;
    }
    z->out[z->olen++] = b;
}

static const uint16_t len_base[] = { 3,4,5,6,7,8,9,10,11,13,15,17,19,23,27,31,35,43,51,59,67,83,99,115,131,163,195,227,258 };
static const uint8_t len_extra[] = { 0,0,0,0,0,0,0,0,1,1,1,1,2,2,2,2,3,3,3,3,4,4,4,4,5,5,5,5,0 };
static const uint16_t dist_base[] = { 1,2,3,4,5,7,9,13,17,25,33,49,65,97,129,193,257,385,513,769,1025,1537,2049,3073,4097,6145,8193,12289,16385,24577 };
static const uint8_t dist_extra[] = { 0,0,0,0,1,1,2,2,3,3,4,4,5,5,6,6,7,7,8,8,9,9,10,10,11,11,12,12,13,13 };

static void inflate_block(inflate_t *z, const huff_t *lit, const huff_t *dist) {
    for (;;) {
        int sym = huff_decode(z, lit);
        if (z->error || sym < 0) return;
        if (sym < 256) { put(z, (uint8_t)sym); continue; }
        if (sym == 256) return;
        sym -= 257;
        if (sym >= 29) { z->error = 1; return; }
        int len = len_base[sym] + getbits(z, len_extra[sym]);
        int ds = huff_decode(z, dist);
        if (ds < 0 || ds >= 30) { z->error = 1; return; }
        size_t d = dist_base[ds] + (size_t)getbits(z, dist_extra[ds]);
        if (d > z->olen) { z->error = 1; return; }
        for (int i = 0; i < len && !z->error; i++) put(z, z->out[z->olen - d]);
    }
}

static int inflate(inflate_t *z) {
    int last;
    do {
        last = getbit(z);
        int type = getbits(z, 2);
        if (type == 0) {                                /* sin comprimir */
            z->nbits = 0;
            if (z->pos + 4 > z->len) return -1;
            unsigned n = z->in[z->pos] | z->in[z->pos + 1] << 8;
            z->pos += 4;
            if (z->pos + n > z->len) return -1;
            for (unsigned i = 0; i < n; i++) put(z, z->in[z->pos++]);
        } else if (type == 1) {                         /* códigos fijos */
            static huff_t lit, dist;
            static int built;
            if (!built) {
                uint8_t l[288];
                int i = 0;
                for (; i < 144; i++) l[i] = 8;
                for (; i < 256; i++) l[i] = 9;
                for (; i < 280; i++) l[i] = 7;
                for (; i < 288; i++) l[i] = 8;
                huff_build(&lit, l, 288);
                for (i = 0; i < 30; i++) l[i] = 5;
                huff_build(&dist, l, 30);
                built = 1;
            }
            inflate_block(z, &lit, &dist);
        } else if (type == 2) {                         /* códigos dinámicos */
            static const uint8_t order[19] = { 16,17,18,0,8,7,9,6,10,5,11,4,12,3,13,2,14,1,15 };
            int hlit = getbits(z, 5) + 257, hdist = getbits(z, 5) + 1, hclen = getbits(z, 4) + 4;
            uint8_t l[320] = { 0 };
            for (int i = 0; i < hclen; i++) l[order[i]] = (uint8_t)getbits(z, 3);
            huff_t cl, lit, dist;
            huff_build(&cl, l, 19);
            memset(l, 0, sizeof l);
            for (int i = 0; i < hlit + hdist && !z->error;) {
                int sym = huff_decode(z, &cl);
                if (sym < 0) return -1;
                if (sym < 16) { l[i++] = (uint8_t)sym; continue; }
                int rep = 0, val = 0;
                if (sym == 16) { if (!i) return -1; val = l[i - 1]; rep = 3 + getbits(z, 2); }
                else if (sym == 17) rep = 3 + getbits(z, 3);
                else rep = 11 + getbits(z, 7);
                if (i + rep > hlit + hdist) return -1;
                while (rep--) l[i++] = (uint8_t)val;
            }
            huff_build(&lit, l, hlit);
            huff_build(&dist, l + hlit, hdist);
            inflate_block(z, &lit, &dist);
        } else return -1;
        if (z->error) return -1;
    } while (!last);
    return 0;
}

/* ---- PNG ---- */

static uint32_t be32(const uint8_t *p) { return (uint32_t)p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }

static int paeth(int a, int b, int c) {
    int p = a + b - c, pa = abs(p - a), pb = abs(p - b), pc = abs(p - c);
    return pa <= pb && pa <= pc ? a : pb <= pc ? b : c;
}

uint32_t *png_load(const char *path, int *w, int *h) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    fseek(f, 0, SEEK_END);
    long size = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (size < 57 || size > 64L * 1024 * 1024) { fclose(f); return NULL; }
    uint8_t *file = malloc((size_t)size);
    if (!file || fread(file, 1, (size_t)size, f) != (size_t)size) { fclose(f); free(file); return NULL; }
    fclose(f);

    uint32_t *img = NULL;
    uint8_t *idat = NULL, *raw = NULL;
    size_t idat_len = 0;
    uint8_t pal[256][4];
    memset(pal, 255, sizeof pal);
    int width = 0, height = 0, depth = 0, ctype = 0, interlace = 0;

    if (memcmp(file, "\x89PNG\r\n\x1a\n", 8)) goto done;
    for (size_t p = 8; p + 12 <= (size_t)size;) {
        uint32_t len = be32(file + p);
        const uint8_t *type = file + p + 4, *data = file + p + 8;
        if (p + 12 + len > (size_t)size) break;
        if (!memcmp(type, "IHDR", 4) && len >= 13) {
            width = (int)be32(data); height = (int)be32(data + 4);
            depth = data[8]; ctype = data[9]; interlace = data[12];
        } else if (!memcmp(type, "PLTE", 4)) {
            for (uint32_t i = 0; i < len / 3 && i < 256; i++) {
                pal[i][0] = data[3 * i]; pal[i][1] = data[3 * i + 1]; pal[i][2] = data[3 * i + 2];
            }
        } else if (!memcmp(type, "tRNS", 4) && ctype == 3) {
            for (uint32_t i = 0; i < len && i < 256; i++) pal[i][3] = data[i];
        } else if (!memcmp(type, "IDAT", 4)) {
            uint8_t *q = realloc(idat, idat_len + len);
            if (!q) goto done;
            idat = q;
            memcpy(idat + idat_len, data, len);
            idat_len += len;
        } else if (!memcmp(type, "IEND", 4)) break;
        p += 12 + len;
    }
    if (width <= 0 || height <= 0 || width > 8192 || height > 8192 || !idat || idat_len < 2) goto done;
    if (interlace) { fprintf(stderr, "%s: PNG entrelazado, no se puede leer\n", path); goto done; }
    int channels = ctype == 0 ? 1 : ctype == 2 ? 3 : ctype == 3 ? 1 : ctype == 4 ? 2 : ctype == 6 ? 4 : 0;
    if (!channels || (depth != 1 && depth != 2 && depth != 4 && depth != 8 && depth != 16)) goto done;

    inflate_t z = { idat + 2, idat_len - 2, 0, 0, 0, NULL, 0, 0, 0 };   /* +2: cabecera zlib */
    if (inflate(&z)) { free(z.out); goto done; }
    raw = z.out;
    size_t bpp = (size_t)(channels * depth + 7) / 8;           /* bytes por píxel (mín. 1) */
    size_t stride = ((size_t)width * channels * depth + 7) / 8;
    if (z.olen < (stride + 1) * (size_t)height) goto done;

    /* deshacer los filtros de cada fila */
    for (int y = 0; y < height; y++) {
        uint8_t *row = raw + y * (stride + 1), *cur = row + 1;
        const uint8_t *prev = y ? raw + (y - 1) * (stride + 1) + 1 : NULL;
        int ft = row[0];
        for (size_t x = 0; x < stride; x++) {
            int a = x >= bpp ? cur[x - bpp] : 0, b = prev ? prev[x] : 0, c = (prev && x >= bpp) ? prev[x - bpp] : 0;
            switch (ft) {
            case 1: cur[x] = (uint8_t)(cur[x] + a); break;
            case 2: cur[x] = (uint8_t)(cur[x] + b); break;
            case 3: cur[x] = (uint8_t)(cur[x] + ((a + b) >> 1)); break;
            case 4: cur[x] = (uint8_t)(cur[x] + paeth(a, b, c)); break;
            default: break;
            }
        }
    }

    img = malloc((size_t)width * height * sizeof *img);
    if (!img) goto done;
    for (int y = 0; y < height; y++) {
        const uint8_t *cur = raw + y * (stride + 1) + 1;
        for (int x = 0; x < width; x++) {
            int s[4];
            for (int c = 0; c < channels; c++) {
                if (depth == 16) s[c] = cur[(x * channels + c) * 2];
                else if (depth == 8) s[c] = cur[x * channels + c];
                else {                                   /* 1, 2 o 4 bits (gris o paleta) */
                    int bit = x * depth, v = cur[bit / 8] >> (8 - depth - bit % 8) & ((1 << depth) - 1);
                    s[c] = ctype == 3 ? v : v * 255 / ((1 << depth) - 1);
                }
            }
            int r, g, b, al = 255;
            switch (ctype) {
            case 0: r = g = b = s[0]; break;
            case 4: r = g = b = s[0]; al = s[1]; break;
            case 2: r = s[0]; g = s[1]; b = s[2]; break;
            case 6: r = s[0]; g = s[1]; b = s[2]; al = s[3]; break;
            default: r = pal[s[0]][0]; g = pal[s[0]][1]; b = pal[s[0]][2]; al = pal[s[0]][3]; break;
            }
            img[y * width + x] = (uint32_t)(r * al / 255) << 16 | (uint32_t)(g * al / 255) << 8 | (uint32_t)(b * al / 255);
        }
    }
    *w = width;
    *h = height;
done:
    free(file);
    free(idat);
    free(raw);
    return img;
}
