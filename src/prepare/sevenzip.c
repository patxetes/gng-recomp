/*
 * sevenzip.c - 7z reader, on top of the LZMA SDK (third_party/lzma).
 *
 * A 7z keeps its files in blocks ("folders" in the SDK), each compressed as one
 * piece. ROM sets are small, so every block is unpacked whole, once, in memory.
 * As with the zips, nothing in the file is trusted.
 */
#include <stdlib.h>
#include <string.h>
#include "archive.h"
#include "../../third_party/lzma/7z.h"
#include "../../third_party/lzma/7zCrc.h"

#define MAX_BLOCK (64u << 20)       /* unpacked size of a block */
#define MAX_TOTAL (512u << 20)      /* and of all of them, against tiny files that unpack forever */
#define MAX_ALLOC (256u << 20)      /* PPMd asks for its dictionary in one piece */

/* ---- memory for the SDK ---- */

static void *sz_alloc(ISzAllocPtr p, size_t n) {
    (void)p;
    /* the sizes come from the file */
    return n && n <= MAX_ALLOC ? malloc(n) : NULL;
}
static void sz_free(ISzAllocPtr p, void *a) { (void)p; free(a); }
static const ISzAlloc alloc = { sz_alloc, sz_free };

/* ---- the archive in memory, as the stream the SDK reads from ---- */

typedef struct { ILookInStream vt; const uint8_t *d; size_t len, pos; } mem_stream_t;

/* 'vt' is the first field, so a pointer to it is a pointer to the whole stream */
static mem_stream_t *mem_of(ILookInStreamPtr p) { return (mem_stream_t *)(void *)(size_t)p; }

static SRes mem_look(ILookInStreamPtr p, const void **buf, size_t *size) {
    mem_stream_t *s = mem_of(p);
    if (*size > s->len - s->pos) *size = s->len - s->pos;
    *buf = s->d + s->pos;
    return SZ_OK;
}

static SRes mem_skip(ILookInStreamPtr p, size_t n) {
    mem_stream_t *s = mem_of(p);
    if (n > s->len - s->pos) return SZ_ERROR_INPUT_EOF;
    s->pos += n;
    return SZ_OK;
}

static SRes mem_read(ILookInStreamPtr p, void *buf, size_t *size) {
    const void *from;
    mem_look(p, &from, size);
    if (*size) memcpy(buf, from, *size);
    return mem_skip(p, *size);
}

static SRes mem_seek(ILookInStreamPtr p, Int64 *pos, ESzSeek origin) {
    mem_stream_t *s = mem_of(p);
    Int64 base = origin == SZ_SEEK_SET ? 0 : origin == SZ_SEEK_CUR ? (Int64)s->pos : (Int64)s->len;
    if (*pos < -base || *pos > (Int64)s->len - base) return SZ_ERROR_INPUT_EOF;
    s->pos = (size_t)(base + *pos);
    *pos = (Int64)s->pos;
    return SZ_OK;
}

/* ---- reader ---- */

int sevenzip_each(const uint8_t *z, size_t len, size_t max, arc_file_t fn, void *ctx, arc_bad_t *bad) {
    mem_stream_t s = { { mem_look, mem_skip, mem_read, mem_seek }, z, len, 0 };
    CSzArEx ar;
    CrcGenerateTable();
    SzArEx_Init(&ar);
    SRes res = SzArEx_Open(&ar, &s.vt, &alloc, &alloc);
    if (res != SZ_OK) {
        SzArEx_Free(&ar, &alloc);
        if (res == SZ_ERROR_UNSUPPORTED) bad->unsupported++;    /* even the file list has a password */
        else bad->damaged++;
        return -1;
    }
    int nread = 0;
    size_t total = 0;
    for (UInt32 b = 0; b < ar.db.NumFolders; b++) {
        const UInt32 first = ar.FolderToFile[b], end = ar.FolderToFile[b + 1];
        int wanted = 0;
        for (UInt32 i = first; i < end; i++) {
            UInt64 n = SzArEx_GetFileSize(&ar, i);
            wanted += n && n <= max;
        }
        if (!wanted) continue;
        UInt64 size = SzAr_GetFolderUnpackSize(&ar.db, b);
        uint8_t *out = NULL;
        res = SZ_ERROR_DATA;
        if (size && size <= MAX_BLOCK && size <= MAX_TOTAL - total && (out = malloc((size_t)size))) {
            total += (size_t)size;
            res = SzAr_DecodeFolder(&ar.db, b, &s.vt, ar.dataPos, out, (size_t)size, &alloc);
        }
        if (res != SZ_OK) {
            free(out);
            if (res == SZ_ERROR_UNSUPPORTED) bad->unsupported += wanted;
            else bad->damaged += wanted;
            continue;
        }
        for (UInt32 i = first; i < end; i++) {
            UInt64 n = SzArEx_GetFileSize(&ar, i), off = ar.UnpackPositions[i] - ar.UnpackPositions[first];
            if (!n || n > max) continue;
            if (off > size || n > size - off || (SzBitWithVals_Check(&ar.CRCs, i)
                && CrcCalc(out + off, (size_t)n) != ar.CRCs.Vals[i])) {
                bad->damaged++;
                continue;
            }
            fn(out + off, (size_t)n, ctx);
            nread++;
        }
        free(out);
    }
    SzArEx_Free(&ar, &alloc);
    return nread;
}
