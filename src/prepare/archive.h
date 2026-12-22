#ifndef GNG_ARCHIVE_H
#define GNG_ARCHIVE_H

#include <stddef.h>
#include <stdint.h>

/* Files that could not be read, and why */
typedef struct {
    int damaged;            /* broken, or not a zip or 7z at all */
    int unsupported;        /* with a password or an unknown compression method */
    char name[128];         /* the first archive with any of that, without its folder */
} arc_bad_t;

/* Called with each file inside an archive. Data is only valid during the call */
typedef void (*arc_file_t)(const uint8_t *data, size_t n, void *ctx);

/* Reads a zip or a 7z, told apart by their contents and not by their name. Calls
   fn for each file inside of up to 'max' bytes (bigger ones cannot be a chip).
   Returns how many files were read, or -1 if the archive cannot be opened. What
   cannot be read is skipped and added to *bad. */
int archive_each(const char *path, size_t max, arc_file_t fn, void *ctx, arc_bad_t *bad);

/* 1 if the name ends like the archives that can be read (.zip or .7z) */
int archive_name(const char *name);

/* The readers of each format, on an archive that is already in memory */
int zip_each(const uint8_t *z, size_t len, size_t max, arc_file_t fn, void *ctx, arc_bad_t *bad);
int sevenzip_each(const uint8_t *z, size_t len, size_t max, arc_file_t fn, void *ctx, arc_bad_t *bad);

#endif
