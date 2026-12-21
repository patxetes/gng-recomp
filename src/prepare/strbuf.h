#ifndef GNG_STRBUF_H
#define GNG_STRBUF_H

#include <stddef.h>

/* Growable text buffer. 'failed' is set (and stays set) if memory runs out,
   so callers can check it once, at the end. */
typedef struct {
    char *p;
    size_t len, cap;
    int failed;
} strbuf_t;

#if defined(__MINGW32__) && defined(__MINGW_PRINTF_FORMAT)
#define SB_PRINTF __attribute__((format(__MINGW_PRINTF_FORMAT, 2, 3)))
#elif defined(__GNUC__)
#define SB_PRINTF __attribute__((format(printf, 2, 3)))
#else
#define SB_PRINTF
#endif

void sb_puts(strbuf_t *b, const char *s);
void sb_printf(strbuf_t *b, const char *fmt, ...) SB_PRINTF;
void sb_clear(strbuf_t *b);     /* empty it, keeping the memory */
void sb_free(strbuf_t *b);

/* Write a file only if its contents change, so make and the compiled-code
   cache do not redo work for nothing. Returns 1 if written, 0 if it was
   already the same, -1 on error. */
int write_if_changed(const char *path, const void *data, size_t len);

#endif
