/*
 * lang.c - Textos del port en varios idiomas.
 *
 * Castellano: src/lang_es.def, compilado dentro.
 * Otros: lang/<código>.txt, en UTF-8, con líneas
 *     # comentario
 *     CLAVE = TEXTO
 *     CLAVE = "  TEXTO CON ESPACIOS AL PRINCIPIO"
 * Las claves son las de lang_es.def, más VERSION_<ID>_NAME y VERSION_<ID>_DESC
 * para las versiones del juego (ID en mayúsculas: VERSION_GNGB_NAME).
 * Si un texto lleva %d, %s... la traducción debe llevar los mismos en el mismo
 * orden; si no, se ignora (y se avisa) para no romper nada.
 *
 * La carpeta se busca en: $GNG_LANG_DIR, <ejecutable>/../lang,
 * <ejecutable>/lang y ./lang.
 */
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "lang.h"
#include "version.h"

static const char *const es_text[TXT_COUNT] = {
    "",
#define X(id, es) es,
#include "lang_es.def"
#undef X
};
static const char *const key_name[TXT_COUNT] = {
    "",
#define X(id, es) #id,
#include "lang_es.def"
#undef X
};

#define MAX_LANGS 16
static char codes[MAX_LANGS][8];
static char names[MAX_LANGS][32];
static int nlangs = -1, cur;
static char dir[600];

static char *text[TXT_COUNT];           /* traducción actual (NULL = castellano) */
static char *vname[64], *vdesc[64];

/* ---- utilidades ---- */

static char *trim(char *s) {
    while (isspace((unsigned char)*s)) s++;
    char *e = s + strlen(s);
    while (e > s && isspace((unsigned char)e[-1])) *--e = 0;
    return s;
}

/* Los especificadores de formato (%d, %02u...) de un texto, en orden */
static void format_sig(const char *s, char *out, size_t n) {
    size_t k = 0;
    for (; *s && k + 2 < n; s++) {
        if (*s != '%') continue;
        if (s[1] == '%') { s++; continue; }
        s++;
        while (*s && strchr("0123456789.-+ #", *s)) s++;
        if (*s) out[k++] = *s;
        if (!*s) break;
    }
    out[k] = 0;
}

static int is_dir(const char *p) {
    DIR *d = opendir(p);
    if (!d) return 0;
    closedir(d);
    return 1;
}

const char *lang_dir(void) {
    static int done;
    if (done) return dir[0] ? dir : NULL;
    done = 1;
    const char *env = getenv("GNG_LANG_DIR");
    if (env && is_dir(env)) { snprintf(dir, sizeof dir, "%s", env); return dir; }
    char exe[512];
    ssize_t n = readlink("/proc/self/exe", exe, sizeof exe - 1);
    if (n > 0) {
        exe[n] = 0;
        char *slash = strrchr(exe, '/');
        if (slash) {
            *slash = 0;
            char p[600];
            snprintf(p, sizeof p, "%s/../share/gng-recomp/lang", exe);   /* instalado */
            if (is_dir(p)) { snprintf(dir, sizeof dir, "%s", p); return dir; }
            snprintf(p, sizeof p, "%s/../lang", exe);
            if (is_dir(p)) { snprintf(dir, sizeof dir, "%s", p); return dir; }
            snprintf(p, sizeof p, "%s/lang", exe);
            if (is_dir(p)) { snprintf(dir, sizeof dir, "%s", p); return dir; }
        }
    }
    if (is_dir("lang")) { snprintf(dir, sizeof dir, "lang"); return dir; }
    return NULL;
}

/* Lee un fichero de idioma. Con 'apply', guarda sus textos; si no, solo
   busca LANGUAGE_NAME para la lista. */
static int read_file(const char *code, int apply, char *name_out, size_t name_n) {
    if (!lang_dir()) return -1;
    char p[600];
    snprintf(p, sizeof p, "%s/%s.txt", lang_dir(), code);
    FILE *f = fopen(p, "r");
    if (!f) return -1;
    char line[1024];
    int lineno = 0, bad = 0;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        char *s = trim(line);
        if (!*s || *s == '#') continue;
        char *eq = strchr(s, '=');
        if (!eq) continue;
        *eq = 0;
        char *key = trim(s), *val = trim(eq + 1);
        size_t vl = strlen(val);                /* "..." para conservar espacios */
        if (vl >= 2 && val[0] == '"' && val[vl - 1] == '"') { val[vl - 1] = 0; val++; }
        if (!strcmp(key, "LANGUAGE_NAME") && name_out) snprintf(name_out, name_n, "%s", val);
        if (!apply) continue;
        int id = -1;
        for (int i = 1; i < TXT_COUNT; i++)
            if (!strcmp(key, key_name[i])) { id = i; break; }
        if (id >= 0) {
            char a[16], b[16];
            format_sig(es_text[id], a, sizeof a);
            format_sig(val, b, sizeof b);
            if (strcmp(a, b)) {
                fprintf(stderr, "%s:%d: %s: los %% no coinciden con el castellano, se ignora\n", p, lineno, key);
                bad++;
                continue;
            }
            free(text[id]);
            text[id] = strdup(val);
            continue;
        }
        /* VERSION_<ID>_NAME / _DESC */
        int found = 0;
        for (int v = 0; v < gng_nversions && v < 64; v++) {
            char kn[64], kd[64], up[32];
            size_t k = 0;
            for (const char *c = gng_versions[v].id; *c && k + 1 < sizeof up; c++) up[k++] = (char)toupper((unsigned char)*c);
            up[k] = 0;
            snprintf(kn, sizeof kn, "VERSION_%s_NAME", up);
            snprintf(kd, sizeof kd, "VERSION_%s_DESC", up);
            if (!strcmp(key, kn)) { free(vname[v]); vname[v] = strdup(val); found = 1; }
            if (!strcmp(key, kd)) { free(vdesc[v]); vdesc[v] = strdup(val); found = 1; }
        }
        if (!found) fprintf(stderr, "%s:%d: clave desconocida %s\n", p, lineno, key);
    }
    fclose(f);
    return bad;
}

static void scan(void) {
    if (nlangs >= 0) return;
    nlangs = 1;
    snprintf(codes[0], sizeof codes[0], "es");
    snprintf(names[0], sizeof names[0], "%s", es_text[TXT_LANGUAGE_NAME]);
    if (!lang_dir()) return;
    DIR *d = opendir(lang_dir());
    if (!d) return;
    struct dirent *e;
    char found[MAX_LANGS][8];
    int nf = 0;
    while ((e = readdir(d)) && nf < MAX_LANGS - 1) {
        size_t L = strlen(e->d_name);
        if (L < 5 || L > 10 || strcmp(e->d_name + L - 4, ".txt")) continue;
        char code[8];
        snprintf(code, sizeof code, "%.*s", (int)(L - 4), e->d_name);
        if (!strcmp(code, "es")) continue;
        snprintf(found[nf++], 8, "%s", code);
    }
    closedir(d);
    /* en orden alfabético, para que la lista no cambie entre ejecuciones */
    for (int i = 0; i < nf; i++)
        for (int j = i + 1; j < nf; j++)
            if (strcmp(found[j], found[i]) < 0) { char t[8]; memcpy(t, found[i], 8); memcpy(found[i], found[j], 8); memcpy(found[j], t, 8); }
    for (int i = 0; i < nf; i++) {
        snprintf(codes[nlangs], sizeof codes[0], "%s", found[i]);
        snprintf(names[nlangs], sizeof names[0], "%s", found[i]);
        read_file(found[i], 0, names[nlangs], sizeof names[0]);
        nlangs++;
    }
}

int lang_count(void) { scan(); return nlangs; }
const char *lang_code(int i) { scan(); return i >= 0 && i < nlangs ? codes[i] : "es"; }
const char *lang_name(int i) { scan(); return i >= 0 && i < nlangs ? names[i] : names[0]; }
int lang_current(void) { return cur; }

int lang_select(const char *code) {
    scan();
    for (int i = 0; i < TXT_COUNT; i++) { free(text[i]); text[i] = NULL; }
    for (int v = 0; v < 64; v++) { free(vname[v]); free(vdesc[v]); vname[v] = vdesc[v] = NULL; }
    cur = 0;
    if (!code || !strcmp(code, "es")) return 0;
    for (int i = 1; i < nlangs; i++)
        if (!strcmp(codes[i], code)) {
            if (read_file(code, 1, NULL, 0) < 0) return -1;
            cur = i;
            return 0;
        }
    return -1;
}

const char *lang_default(void) {
    const char *vars[] = { "LANGUAGE", "LC_ALL", "LC_MESSAGES", "LANG" };
    scan();
    for (int k = 0; k < 4; k++) {
        const char *v = getenv(vars[k]);
        if (!v || !*v || !strcmp(v, "C") || !strcmp(v, "POSIX")) continue;
        for (int i = 0; i < nlangs; i++)
            if (!strncmp(v, codes[i], strlen(codes[i]))) return codes[i];
        return nlangs > 1 ? "en" : "es";        /* otro idioma: inglés si lo hay */
    }
    return "es";
}

const char *tr(int id) {
    if (id < 0 || id >= TXT_COUNT) return "";
    return text[id] ? text[id] : es_text[id];
}

const char *tr_version_name(int idx) {
    if (idx < 0 || idx >= gng_nversions) return "";
    return idx < 64 && vname[idx] ? vname[idx] : gng_versions[idx].name;
}

const char *tr_version_desc(int idx) {
    if (idx < 0 || idx >= gng_nversions) return "";
    return idx < 64 && vdesc[idx] ? vdesc[idx] : gng_versions[idx].desc;
}
