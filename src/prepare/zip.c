/*
 * zip.c - Minimal zip reader (stored and deflate), with no dependencies.
 *
 * The files come from the player, so nothing in them is trusted: every offset
 * and size is checked before using it.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "zip.h"

#define MAX_ZIP (64u << 20)     /* the biggest GnG set is under 200 KB */

uint32_t zip_crc32(const uint8_t *p, size_t n) {
    uint32_t c = 0xFFFFFFFFu;
    while (n--) {
        c ^= *p++;
        for (int k = 0; k < 8; k++) c = c >> 1 ^ (0xEDB88320u & (0u - (c & 1)));
    }
    return ~c;
}

/* ---- inflate (RFC 1951) ---- */

typedef struct {
    const uint8_t *in;
    size_t inlen, pos;
    uint32_t bits;
    int nbits;
    int err;
} bits_t;

static unsigned get_bits(bits_t *b, int n) {
    while (b->nbits < n) {
        if (b->pos >= b->inlen) { b->err = 1; return 0; }
        b->bits |= (uint32_t)b->in[b->pos++] << b->nbits;
        b->nbits += 8;
    }
    unsigned v = b->bits & ((1u << n) - 1);
    b->bits >>= n;
    b->nbits -= n;
    return v;
}

typedef struct { uint16_t count[16], sym[288]; } huff_t;

/* Canonical Huffman code from its lengths. Returns -1 if it is over-subscribed */
static int huff_build(huff_t *h, const uint8_t *len, int n) {
    uint16_t offs[16];
    memset(h, 0, sizeof *h);
    for (int i = 0; i < n; i++) h->count[len[i]]++;
    h->count[0] = 0;
    int left = 1;
    for (int i = 1; i < 16; i++) {
        left = (left << 1) - h->count[i];
        if (left < 0) return -1;
    }
    offs[1] = 0;
    for (int i = 1; i < 15; i++) offs[i + 1] = (uint16_t)(offs[i] + h->count[i]);
    for (int i = 0; i < n; i++) if (len[i]) h->sym[offs[len[i]]++] = (uint16_t)i;
    return 0;
}

static int huff_get(bits_t *b, const huff_t *h) {
    int code = 0, first = 0, index = 0;
    for (int l = 1; l < 16; l++) {
        code |= (int)get_bits(b, 1);
        if (b->err) return -1;
        int count = h->count[l];
        if (code - count < first) return h->sym[index + (code - first)];
        index += count;
        first = (first + count) << 1;
        code <<= 1;
    }
    return -1;
}

int zip_inflate(const uint8_t *in, size_t inlen, uint8_t *out, size_t outlen) {
    static const uint16_t len_base[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31,
        35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
    static const uint8_t len_extra[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2,
        3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
    static const uint16_t dist_base[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129,
        193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
    static const uint8_t dist_extra[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6,
        7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
    static const uint8_t order[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };
    bits_t b = { in, inlen, 0, 0, 0, 0 };
    size_t o = 0;
    int last;
    do {
        last = (int)get_bits(&b, 1);
        unsigned type = get_bits(&b, 2);
        if (b.err) return -1;
        if (type == 0) {                        /* stored block */
            b.bits = 0;
            b.nbits = 0;                        /* go to the next byte */
            if (b.inlen - b.pos < 4) return -1;
            const uint8_t *p = in + b.pos;
            size_t n = (size_t)(p[0] | p[1] << 8);
            if ((n ^ 0xFFFF) != (size_t)(p[2] | p[3] << 8)) return -1;
            b.pos += 4;
            if (n > b.inlen - b.pos || n > outlen - o) return -1;
            memcpy(out + o, in + b.pos, n);
            b.pos += n;
            o += n;
            continue;
        }
        if (type == 3) return -1;
        huff_t lit, dist;
        uint8_t len[320];
        if (type == 1) {                        /* fixed codes */
            int i = 0;
            for (; i < 144; i++) len[i] = 8;
            for (; i < 256; i++) len[i] = 9;
            for (; i < 280; i++) len[i] = 7;
            for (; i < 288; i++) len[i] = 8;
            huff_build(&lit, len, 288);
            for (i = 0; i < 30; i++) len[i] = 5;
            huff_build(&dist, len, 30);
        } else {                                /* codes sent in the block */
            int nlen = (int)get_bits(&b, 5) + 257, ndist = (int)get_bits(&b, 5) + 1;
            int ncode = (int)get_bits(&b, 4) + 4;
            if (b.err || nlen > 286 || ndist > 30) return -1;
            memset(len, 0, 19);
            for (int i = 0; i < ncode; i++) len[order[i]] = (uint8_t)get_bits(&b, 3);
            if (b.err || huff_build(&lit, len, 19)) return -1;
            for (int i = 0; i < nlen + ndist; ) {
                int s = huff_get(&b, &lit);
                if (s < 0) return -1;
                if (s < 16) { len[i++] = (uint8_t)s; continue; }
                if (s == 16 && i == 0) return -1;
                uint8_t v = s == 16 ? len[i - 1] : 0;
                int rep = s == 16 ? 3 + (int)get_bits(&b, 2)
                        : s == 17 ? 3 + (int)get_bits(&b, 3) : 11 + (int)get_bits(&b, 7);
                if (b.err || i + rep > nlen + ndist) return -1;
                while (rep--) len[i++] = v;
            }
            uint8_t dlen[30];
            memcpy(dlen, len + nlen, (size_t)ndist);
            if (huff_build(&lit, len, nlen) || huff_build(&dist, dlen, ndist)) return -1;
        }
        for (;;) {
            int s = huff_get(&b, &lit);
            if (s < 0) return -1;
            if (s == 256) break;
            if (s < 256) {
                if (o >= outlen) return -1;
                out[o++] = (uint8_t)s;
                continue;
            }
            s -= 257;
            if (s >= 29) return -1;
            size_t n = len_base[s] + get_bits(&b, len_extra[s]);
            int d = huff_get(&b, &dist);
            if (d < 0 || d >= 30) return -1;
            size_t back = dist_base[d] + get_bits(&b, dist_extra[d]);
            if (b.err || back > o || n > outlen - o) return -1;
            for (; n; n--, o++) out[o] = out[o - back];
        }
    } while (!last);
    return o == outlen ? 0 : -1;
}

/* ---- zip ---- */

static uint32_t rd16(const uint8_t *p) { return (uint32_t)(p[0] | p[1] << 8); }
static uint32_t rd32(const uint8_t *p) { return rd16(p) | rd16(p + 2) << 16; }

static uint8_t *read_all(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    uint8_t *d = NULL;
    long n;
    if (!fseek(f, 0, SEEK_END) && (n = ftell(f)) > 0 && (unsigned long)n <= MAX_ZIP
        && !fseek(f, 0, SEEK_SET) && (d = malloc((size_t)n))) {
        if (fread(d, 1, (size_t)n, f) == (size_t)n) *len = (size_t)n;
        else { free(d); d = NULL; }
    }
    fclose(f);
    return d;
}

/* One entry: 'c' is its central directory header, 'shift' the bytes before the zip itself */
static int read_entry(const uint8_t *z, size_t len, const uint8_t *c, size_t shift, size_t usize,
                      uint8_t *out) {
    uint32_t method = rd16(c + 10), crc = rd32(c + 16);
    size_t csize = rd32(c + 20), off = (size_t)rd32(c + 42) + shift;
    if (rd16(c + 8) & 1) return -1;                             /* encrypted */
    if (off > len || len - off < 30 || rd32(z + off) != 0x04034B50u) return -1;
    size_t skip = 30 + rd16(z + off + 26) + rd16(z + off + 28);
    if (skip > len - off || csize > len - off - skip) return -1;
    const uint8_t *data = z + off + skip;
    if (method == 0) {
        if (csize != usize) return -1;
        memcpy(out, data, usize);
    } else if (method != 8 || zip_inflate(data, csize, out, usize)) {
        return -1;
    }
    return zip_crc32(out, usize) == crc ? 0 : -1;
}

int zip_each(const char *path, size_t max, void (*fn)(const uint8_t *data, size_t n, void *ctx),
             void *ctx, int *bad) {
    size_t len = 0;
    int nread = -1;
    if (bad) *bad = 0;
    uint8_t *z = read_all(path, &len);
    if (!z) return -1;
    if (len < 22) goto end;
    /* The end record is the last thing, after which only a comment of up to 64 KB can follow */
    size_t e = len - 22, stop = e > 0xFFFF ? e - 0xFFFF : 0;
    while (rd32(z + e) != 0x06054B50u) {
        if (e == stop) goto end;
        e--;
    }
    size_t cd_size = rd32(z + e + 12), cd_off = rd32(z + e + 16);
    if (cd_size > e || cd_off > e - cd_size) goto end;
    size_t p = e - cd_size, shift = p - cd_off;
    uint8_t *buf = malloc(max ? max : 1);
    if (!buf) goto end;
    nread = 0;
    while (e - p >= 46 && rd32(z + p) == 0x02014B50u) {
        size_t usize = rd32(z + p + 24), nlen = rd16(z + p + 28);
        size_t total = 46 + nlen + rd16(z + p + 30) + rd16(z + p + 32);
        if (total > e - p) break;
        const int is_dir = nlen && z[p + 46 + nlen - 1] == '/';
        if (!is_dir && usize && usize <= max) {
            if (read_entry(z, len, z + p, shift, usize, buf) == 0) { fn(buf, usize, ctx); nread++; }
            else if (bad) (*bad)++;
        }
        p += total;
    }
    free(buf);
end:
    free(z);
    return nread;
}
