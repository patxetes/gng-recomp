#ifndef GNG_ZIP_H
#define GNG_ZIP_H

#include <stddef.h>
#include <stdint.h>

/* CRC-32 of zip files, the one MAME uses to identify chips */
uint32_t zip_crc32(const uint8_t *p, size_t n);

/* Decompress raw deflate data into exactly 'outlen' bytes. Returns 0 if it is fine. */
int zip_inflate(const uint8_t *in, size_t inlen, uint8_t *out, size_t outlen);

/* Calls fn(data, size, ctx) for each file inside the zip of up to 'max' bytes
   (bigger ones cannot be a chip). Data is only valid during the call.
   Returns the number of files read, or -1 if it is not a valid zip. Damaged,
   encrypted or unknown-method entries are skipped and counted in *bad. */
int zip_each(const char *path, size_t max, void (*fn)(const uint8_t *data, size_t n, void *ctx),
             void *ctx, int *bad);

#endif
