#ifndef GNG_SIGN_H
#define GNG_SIGN_H

#include <stddef.h>
#include <stdint.h>

/* Signature of a line of the port's own files (SipHash-2-4 with a fixed key).
   The code is public (GPL), so anyone can work it out: it only means that opening
   the file and changing a number is not enough. */

#define SIGN_ROTL(x, b) (uint64_t)(((x) << (b)) | ((x) >> (64 - (b))))
#define SIGN_ROUND do { \
    v0 += v1; v1 = SIGN_ROTL(v1, 13); v1 ^= v0; v0 = SIGN_ROTL(v0, 32); \
    v2 += v3; v3 = SIGN_ROTL(v3, 16); v3 ^= v2; \
    v0 += v3; v3 = SIGN_ROTL(v3, 21); v3 ^= v0; \
    v2 += v1; v1 = SIGN_ROTL(v1, 17); v1 ^= v2; v2 = SIGN_ROTL(v2, 32); } while (0)

static inline uint64_t sign_text(const char *s, size_t len) {
    const uint8_t *in = (const uint8_t *)s;
    const uint64_t k0 = 0x476e47724d61636bULL, k1 = 0x417274687572b0b7ULL;
    uint64_t v0 = 0x736f6d6570736575ULL ^ k0, v1 = 0x646f72616e646f6dULL ^ k1;
    uint64_t v2 = 0x6c7967656e657261ULL ^ k0, v3 = 0x7465646279746573ULL ^ k1;
    uint64_t b = (uint64_t)len << 56;
    size_t i = 0;
    for (; i + 8 <= len; i += 8) {
        uint64_t m = 0;
        for (int k = 0; k < 8; k++) m |= (uint64_t)in[i + k] << (8 * k);
        v3 ^= m; SIGN_ROUND; SIGN_ROUND; v0 ^= m;
    }
    for (int k = 0; i + k < len; k++) b |= (uint64_t)in[i + k] << (8 * k);
    v3 ^= b; SIGN_ROUND; SIGN_ROUND; v0 ^= b;
    v2 ^= 0xff; SIGN_ROUND; SIGN_ROUND; SIGN_ROUND; SIGN_ROUND;
    return v0 ^ v1 ^ v2 ^ v3;
}

#endif
