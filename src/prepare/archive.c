/*
 * archive.c - The player's archives: loads the file and calls the reader of its format.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "archive.h"

#define MAX_ARCHIVE (64u << 20)     /* the biggest GnG set is under 200 KB */

static uint8_t *read_all(const char *path, size_t *len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    uint8_t *d = NULL;
    long n;
    if (!fseek(f, 0, SEEK_END) && (n = ftell(f)) > 0 && (unsigned long)n <= MAX_ARCHIVE
        && !fseek(f, 0, SEEK_SET) && (d = malloc((size_t)n))) {
        if (fread(d, 1, (size_t)n, f) == (size_t)n) *len = (size_t)n;
        else { free(d); d = NULL; }
    }
    fclose(f);
    return d;
}

int archive_each(const char *path, size_t max, arc_file_t fn, void *ctx, arc_bad_t *bad) {
    static const uint8_t sig_7z[6] = { '7', 'z', 0xBC, 0xAF, 0x27, 0x1C };
    size_t len = 0;
    uint8_t *z = read_all(path, &len);
    if (!z) { bad->damaged++; return -1; }
    int r = len >= sizeof sig_7z && !memcmp(z, sig_7z, sizeof sig_7z)
          ? sevenzip_each(z, len, max, fn, ctx, bad) : zip_each(z, len, max, fn, ctx, bad);
    free(z);
    return r;
}

static int ends_with(const char *name, const char *ext) {
    size_t n = strlen(name), e = strlen(ext);
    if (n < e) return 0;
    for (name += n - e; *ext; name++, ext++) {
        char c = *name >= 'A' && *name <= 'Z' ? (char)(*name + 32) : *name;
        if (c != *ext) return 0;
    }
    return 1;
}

int archive_name(const char *name) { return ends_with(name, ".zip") || ends_with(name, ".7z"); }
