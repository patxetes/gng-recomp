/*
 * strbuf.c - Growable text buffer and "write only if it changes".
 */
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "strbuf.h"
#include "../platform.h"

static int reserve(strbuf_t *b, size_t extra) {
    if (b->failed) return -1;
    if (b->len + extra + 1 <= b->cap) return 0;
    size_t cap = b->cap ? b->cap : 4096;
    while (cap < b->len + extra + 1) cap *= 2;
    char *p = realloc(b->p, cap);
    if (!p) { b->failed = 1; return -1; }
    b->p = p;
    b->cap = cap;
    return 0;
}

void sb_puts(strbuf_t *b, const char *s) {
    size_t n = strlen(s);
    if (reserve(b, n)) return;
    memcpy(b->p + b->len, s, n + 1);
    b->len += n;
}

void sb_printf(strbuf_t *b, const char *fmt, ...) {
    char tmp[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tmp, sizeof tmp, fmt, ap);
    va_end(ap);
    if (n < 0) { b->failed = 1; return; }
    if ((size_t)n < sizeof tmp) { sb_puts(b, tmp); return; }
    if (reserve(b, (size_t)n)) return;
    va_start(ap, fmt);
    vsnprintf(b->p + b->len, (size_t)n + 1, fmt, ap);
    va_end(ap);
    b->len += (size_t)n;
}

void sb_clear(strbuf_t *b) {
    b->len = 0;
    if (b->p) b->p[0] = 0;
}

void sb_free(strbuf_t *b) {
    free(b->p);
    memset(b, 0, sizeof *b);
}

static int same_contents(const char *path, const void *data, size_t len) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    const unsigned char *d = data;
    unsigned char buf[16384];
    size_t pos = 0, n;
    int same = 1;
    while (same && (n = fread(buf, 1, sizeof buf, f)) > 0) {
        if (n > len - pos || memcmp(buf, d + pos, n)) same = 0;
        pos += n;
    }
    if (ferror(f) || pos != len) same = 0;
    fclose(f);
    return same;
}

int write_if_changed(const char *path, const void *data, size_t len) {
    if (same_contents(path, data, len)) return 0;
    /* into another file first: if it is interrupted, half a file is never taken for good */
    char tmp[1024];
    if (snprintf(tmp, sizeof tmp, "%s.tmp", path) >= (int)sizeof tmp) return -1;
    FILE *f = fopen(tmp, "wb");
    if (!f) return -1;
    int ok = fwrite(data, 1, len, f) == len;
    if (fclose(f)) ok = 0;
    if (!ok || plat_rename(tmp, path)) { remove(tmp); return -1; }
    return 1;
}
