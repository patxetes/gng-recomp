#ifndef GNG_RECOMP_H
#define GNG_RECOMP_H

#include <stddef.h>
#include <stdint.h>

#define RECOMP_CHUNKS 16        /* files the generated code is split into */
#define RECOMP_MAX_HOOKS 12

/* On reaching 'addr' the generated code asks gng_hook(id) (src/debug.c);
   if it returns 1, it jumps to 'dest' instead of going on. id 0 = unused slot. */
typedef struct { uint16_t addr, dest; int id; } recomp_hook_t;

typedef struct {
    int instructions;       /* translated instructions */
    int unsupported;        /* swi, cwai...: only reached if data runs as code */
} recomp_stats_t;

/* Receives each generated C file: name without extension ("gngb_code_00") and
   text, ended in 0. Returns 0 to go on. */
typedef int (*recomp_sink_t)(void *ctx, const char *name, const char *text, size_t len);

/* Translate a program (the 0x18000 bytes of the maincpu region) into the files
   <prefix>_code_00..15 and <prefix>_dispatch, which it hands to 'sink' one by
   one. The entry point is <prefix>_cpu_run(). 'ram_code' is the address (bank 3) of the routine that
   the game copies to RAM at 1a00, or -1 if it does not have one.
   Returns 0, or -1 if the sink fails or memory runs out. */
int recomp_generate(const uint8_t *rom, const char *prefix, int ram_code,
                    const recomp_hook_t hooks[RECOMP_MAX_HOOKS],
                    recomp_sink_t sink, void *ctx, recomp_stats_t *stats);

#endif
