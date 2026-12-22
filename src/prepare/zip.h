#ifndef GNG_ZIP_H
#define GNG_ZIP_H

#include <stddef.h>
#include <stdint.h>

/* CRC-32 of zip files, the one MAME uses to identify chips */
uint32_t zip_crc32(const uint8_t *p, size_t n);

/* Decompress raw deflate data into exactly 'outlen' bytes. Returns 0 if it is fine. */
int zip_inflate(const uint8_t *in, size_t inlen, uint8_t *out, size_t outlen);

#endif
