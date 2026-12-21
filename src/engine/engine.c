/*
 * engine.c - Version table and game code of the engine without the game.
 *
 * The compiled code is kept in <data>/code/<code>-<system>-<key>.o. The key
 * depends on everything that affects the result (the program, the recompiler,
 * the headers it uses and the TinyCC revision), so an old file is never used:
 * its name no longer matches and a new one is made. That needs only
 * maincpu.bin, not the player's ROMs.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <process.h>
#define getpid _getpid
#else
#include <unistd.h>
#endif

#ifdef __GLIBC__
#include <malloc.h>
#endif

#include "engine.h"
#include "libtcc.h"
#include "../cpu.h"
#include "../lang.h"
#include "../platform.h"
#include "../runtime.h"
#include "../version.h"
#include "../prepare/prepare.h"
#include "../prepare/zip.h"

/* Made by the Makefile: engine_headers[] (cpu.h and runtime.h as text),
   ENGINE_SOURCES_SUM (checksum of the recompiler) and ENGINE_TCC_REV */
#include "engine_gen.h"

#if defined(_WIN32)
#define OS_NAME "windows"
#elif defined(__APPLE__)
#define OS_NAME "macos"
#else
#define OS_NAME "linux"
#endif
#if defined(__x86_64__)
#define SYSTEM OS_NAME "-x64"
#else
#define SYSTEM OS_NAME "-arm64"
#endif

/* All that the generated code needs from the system's <stdint.h> */
static const char c_types[] =
    "typedef signed char int8_t; typedef unsigned char uint8_t;\n"
    "typedef short int16_t; typedef unsigned short uint16_t;\n"
    "typedef int int32_t; typedef unsigned int uint32_t;\n"
#ifdef _WIN32
    /* On Windows, code can only reach the engine's variables as if they were in a DLL */
    "#define extern extern __declspec(dllimport)\n"
#endif
    ;

static const char c_options[] = "-nostdinc -nostdlib -w";

/* ---- version table ---- */

static gng_version_t *table;
static const rom_version_t **source;    /* where each entry of the table comes from */
const gng_version_t *gng_versions;
int gng_nversions;
static char data_dir[512];

int engine_has_data(const char *dir) {
    for (int i = 0; i < rom_nversions; i++) if (prep_version_ready(dir, &rom_versions[i])) return 1;
    return 0;
}

void engine_scan(const char *dir) {
    /* one spare, empty entry: version_cur() always has something to return */
    if (!table) table = calloc((size_t)rom_nversions + 1, sizeof *table);
    if (!source) source = calloc((size_t)rom_nversions + 1, sizeof *source);
    if (!table || !source) { fprintf(stderr, "Out of memory\n"); exit(1); }
    snprintf(data_dir, sizeof data_dir, "%s", dir);
#ifdef __GLIBC__
    /* TinyCC runs the code from malloc'd memory. SELinux (Fedora and others) does not
       allow that in the heap, where glibc may put big blocks after freeing one;
       with a fixed threshold they are always mapped apart, which is allowed */
    mallopt(M_MMAP_THRESHOLD, 1 << 20);
#endif
    int n = 0;
    for (int i = 0; i < rom_nversions; i++) {
        const rom_version_t *v = &rom_versions[i];
        if (!prep_version_ready(dir, v)) continue;
        source[n] = v;
        table[n++] = (gng_version_t){ v->id, v->name, v->desc, NULL, v->cross, v->invincible, v->hw, v->hidden };
    }
    table[n] = (gng_version_t){ .id = "", .name = "", .desc = "" };
    gng_versions = table;
    gng_nversions = n;
}

/* ---- TinyCC ---- */

static void on_error(void *ctx, const char *msg) {
    (void)ctx;
    fprintf(stderr, "TinyCC: %s\n", msg);
}

static TCCState *new_state(int output) {
    TCCState *s = tcc_new();
    if (!s) return NULL;
    tcc_set_error_func(s, NULL, on_error);
    tcc_set_options(s, c_options);
    tcc_set_output_type(s, output);
    return s;
}

/* The recompiler hands over each file it generates: compile it straight from memory */
static int compile_text(void *ctx, const char *name, const char *text, size_t len) {
    static const char last_include[] = "#include \"runtime.h\"\n";
    (void)name; (void)len;
    const char *body = strstr(text, last_include);
    if (!body) return -1;
    body += sizeof last_include - 1;        /* the headers are already in engine_headers */
    size_t lt = sizeof c_types - 1, lh = strlen(engine_headers), lb = strlen(body);
    char *all = malloc(lt + lh + lb + 1);
    if (!all) return -1;
    memcpy(all, c_types, lt);
    memcpy(all + lt, engine_headers, lh);
    memcpy(all + lt + lh, body, lb + 1);
    int r = tcc_compile_string(ctx, all);
    free(all);
    return r;
}

static int compile_all(TCCState *s, const rom_version_t *v, const uint8_t *rom) {
    return recomp_generate(rom, v->code, v->ram_code, v->hooks, compile_text, s, NULL);
}

/* ---- loaded code ---- */

typedef struct {
    const char *code;
    TCCState *state;        /* owns the memory where the code runs */
    engine_code_t run;
} loaded_t;
static loaded_t cur, prev;

/* Link the state in memory. On success the state belongs to 'l' */
static int link_state(TCCState *s, const rom_version_t *v, loaded_t *l) {
#define SYM(x) tcc_add_symbol(s, #x, (const void *)&x)
    SYM(c); SYM(cycles); SYM(irq_line); SYM(dbg_pc); SYM(cpu_stop);
    SYM(RD8); SYM(WR8); SYM(current_bank); SYM(fatal); SYM(gng_hook);
#undef SYM
    char name[40];
    snprintf(name, sizeof name, "%s_cpu_run", v->code);
    if (tcc_relocate(s) < 0) return -1;
    engine_code_t run = (engine_code_t)tcc_get_symbol(s, name);
    if (!run) return -1;
    *l = (loaded_t){ v->code, s, run };
    return 0;
}

/* ---- saved code ---- */

/* After the object goes this mark with its size, to notice a file cut short */
typedef struct { char magic[8]; uint64_t size; } trailer_t;
static const char trailer_magic[8] = "GNGCODE";

static uint32_t cache_key(const rom_version_t *v, const uint8_t *rom) {
    char b[256 + RECOMP_MAX_HOOKS * 24];
    int n = snprintf(b, sizeof b, "%s %s %s %08x %08x %d", ENGINE_TCC_REV, ENGINE_SOURCES_SUM, c_options,
                     (unsigned)zip_crc32((const uint8_t *)engine_headers, strlen(engine_headers)),
                     (unsigned)zip_crc32(rom, MAINCPU_SIZE), v->ram_code);
    for (int i = 0; i < RECOMP_MAX_HOOKS; i++)
        n += snprintf(b + n, sizeof b - (size_t)n, " %x>%x:%d", (unsigned)v->hooks[i].addr,
                      (unsigned)v->hooks[i].dest, v->hooks[i].id);
    return zip_crc32((const uint8_t *)b, (size_t)n);
}

/* Where the compiled code can be: with the data or, if that cannot be written
   (a system-wide install), in the user's folder */
static int cache_dir(int which, char *buf, size_t n) {
    int l = which == 0 ? snprintf(buf, n, "%s/code", data_dir)
                       : snprintf(buf, n, "%s/code", plat_user_data_dir());
    return l > 0 && (size_t)l < n;
}

static int whole_object(const char *path) {
    FILE *f = fopen(path, "rb");
    if (!f) return 0;
    trailer_t t;
    long end = -1;
    int ok = !fseek(f, -(long)sizeof t, SEEK_END) && (end = ftell(f)) > 0
             && fread(&t, sizeof t, 1, f) == 1 && !memcmp(t.magic, trailer_magic, 8) && t.size == (uint64_t)end;
    fclose(f);
    return ok;
}

static int load_object(const char *path, const rom_version_t *v, loaded_t *l) {
    if (!whole_object(path)) return -1;
    TCCState *s = new_state(TCC_OUTPUT_MEMORY);
    if (!s) return -1;
    if (tcc_add_file(s, path) >= 0 && link_state(s, v, l) == 0) return 0;
    tcc_delete(s);
    return -1;
}

static int save_object(TCCState *s, const char *path) {
    if (tcc_output_file(s, path) < 0) return -1;
    FILE *f = fopen(path, "ab");
    if (!f) return -1;
    trailer_t t;
    memcpy(t.magic, trailer_magic, 8);
    int ok = !fseek(f, 0, SEEK_END);
    long n = ftell(f);
    t.size = (uint64_t)n;
    ok = ok && n > 0 && fwrite(&t, sizeof t, 1, f) == 1;
    if (fclose(f)) ok = 0;
    return ok ? 0 : -1;
}

typedef struct { const char *dir, *prefix, *keep; } cleanup_t;

static void remove_old(const char *name, void *ctx) {
    const cleanup_t *k = ctx;
    if (strncmp(name, k->prefix, strlen(k->prefix)) || !strcmp(name, k->keep)) return;
    char p[900];
    snprintf(p, sizeof p, "%s/%s", k->dir, name);
    remove(p);
}

/* Compile and save. Returns 0 with the full path in 'path' */
static int build_object(const rom_version_t *v, const uint8_t *rom, const char *name, const char *prefix,
                        char *path, size_t n) {
    char probe[700], dir[600], tmp[900];
    int which;
    /* find a writable folder before spending time compiling */
    for (which = 0; which < 2; which++) {
        if (!cache_dir(which, dir, sizeof dir)) continue;
        plat_mkdir(dir);
        snprintf(probe, sizeof probe, "%s/.write-%d", dir, (int)getpid());
        FILE *f = fopen(probe, "wb");
        if (f) { fclose(f); remove(probe); break; }
    }
    if (which == 2) return -1;
    TCCState *s = new_state(TCC_OUTPUT_OBJ);
    if (!s) return -1;
    snprintf(tmp, sizeof tmp, "%s/.tmp-%s-%d", dir, v->code, (int)getpid());
    snprintf(path, n, "%s/%s", dir, name);
    int ok = compile_all(s, v, rom) == 0 && save_object(s, tmp) == 0 && plat_rename(tmp, path) == 0;
    tcc_delete(s);
    if (!ok) { remove(tmp); return -1; }
    cleanup_t k = { dir, prefix, name };
    plat_list_dir(dir, remove_old, &k);
    return 0;
}

static uint8_t *read_program(const rom_version_t *v) {
    char p[700];
    snprintf(p, sizeof p, "%s/%s/maincpu.bin", data_dir, v->id);
    uint8_t *rom = malloc(MAINCPU_SIZE);
    FILE *f = rom ? fopen(p, "rb") : NULL;
    size_t n = f ? fread(rom, 1, MAINCPU_SIZE, f) : 0;
    if (f) fclose(f);
    if (n == MAINCPU_SIZE) return rom;
    free(rom);
    return NULL;
}

static void unload(loaded_t *l) {
    if (l->state) tcc_delete(l->state);
    memset(l, 0, sizeof *l);
}

void engine_release_previous(void) { unload(&prev); }

engine_code_t engine_load(int i) {
    const rom_version_t *v = source[i];
    uint8_t *rom = read_program(v);
    if (!rom) return NULL;
    /* Versions with the same program share the code, so switching needs no reload */
    if (cur.run && !strcmp(cur.code, v->code)) { free(rom); return cur.run; }

    char prefix[64], name[96], dir[600], path[900];
    loaded_t l = {0};
    snprintf(prefix, sizeof prefix, "%s-" SYSTEM "-", v->code);
    snprintf(name, sizeof name, "%s%08x.o", prefix, (unsigned)cache_key(v, rom));
    for (int k = 0; k < 2 && !l.run; k++) {
        if (!cache_dir(k, dir, sizeof dir)) continue;
        snprintf(path, sizeof path, "%s/%s", dir, name);
        load_object(path, v, &l);
    }
    if (!l.run) {
        printf(tr(TXT_C_COMPILING), v->id);
        putchar('\n');
        fflush(stdout);
        if (build_object(v, rom, name, prefix, path, sizeof path) || load_object(path, v, &l)) {
            /* nowhere to save it: compile for this run only */
            TCCState *s = new_state(TCC_OUTPUT_MEMORY);
            if (s && (compile_all(s, v, rom) || link_state(s, v, &l))) { tcc_delete(s); l.run = NULL; }
        }
    }
    free(rom);
    if (!l.run) return NULL;
    unload(&prev);
    prev = cur;
    cur = l;
    return cur.run;
}
