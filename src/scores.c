/*
 * scores.c - Tabla de puntuaciones del port.
 *
 * Histórico del port, aparte de la tabla del propio juego (que se borra al
 * apagar, como en la recreativa). Al acabar la partida ($02 deja de ser 2,
 * después de las iniciales y de la cuenta atrás de continuar) se mira la
 * puntuación de cada jugador ($68-$6B; el otro en su bloque +0x3E0) y, si
 * entra entre las 10 mejores de esa versión, se apunta en silencio con las
 * iniciales que puso en la tabla del juego (o las últimas que usó, si esta
 * vez no entró en la del juego). Marcas T/R/V: trucos, procesador rápido,
 * cambio de versión a mitad de partida.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "scores.h"
#include "platform.h"
#include "cpu.h"
#include "runtime.h"
#include "debug.h"
#include "gamevars.h"
#include "version.h"

#define MAX_SCORES 2000
#define RAM_OTHER  0x03E0          /* el bloque del otro jugador: $0440 = $60 + 0x3E0 */
#define RAM_CURRENT_PLAYER 0x27
#define RAM_SUBSTATE 0x05          /* subestado del modo partida */
#define SUB_CONTINUE 4             /* ... pantalla de continuar */

static score_t list[MAX_SCORES];
static int n;
static char file[600];

static int active, flags, players, in_transfer;
static int last_index = -1;

static uint32_t bcd_score(const uint8_t *p) {
    uint32_t v = 0;
    for (int i = 0; i < 4; i++) v = v * 100 + (uint32_t)((p[i] >> 4) * 10 + (p[i] & 15));
    return v;
}

/* ---- Firma de cada línea ----
   Para que el fichero no se pueda retocar a mano sin más, cada línea lleva al
   final una firma: SipHash-2-4 de la línea con una clave fija. El código es
   público (GPL), así que quien quiera puede calcularla; solo evita que baste
   con abrir el fichero y cambiar un número. Las líneas con la firma mal se
   ignoran (y se quedan en el fichero, por si acaso). */

static const uint64_t SIG_K0 = 0x476e47724d61636bULL, SIG_K1 = 0x417274687572b0b7ULL;
#define HEADER "# gng-recomp: puntuaciones v2 (cada linea va firmada; si se toca, deja de valer)"

#define ROTL(x, b) (uint64_t)(((x) << (b)) | ((x) >> (64 - (b))))
#define SIPROUND do { \
    v0 += v1; v1 = ROTL(v1, 13); v1 ^= v0; v0 = ROTL(v0, 32); \
    v2 += v3; v3 = ROTL(v3, 16); v3 ^= v2; \
    v0 += v3; v3 = ROTL(v3, 21); v3 ^= v0; \
    v2 += v1; v1 = ROTL(v1, 17); v1 ^= v2; v2 = ROTL(v2, 32); } while (0)

static uint64_t siphash(const uint8_t *in, size_t len) {
    uint64_t v0 = 0x736f6d6570736575ULL ^ SIG_K0, v1 = 0x646f72616e646f6dULL ^ SIG_K1;
    uint64_t v2 = 0x6c7967656e657261ULL ^ SIG_K0, v3 = 0x7465646279746573ULL ^ SIG_K1;
    uint64_t b = (uint64_t)len << 56;
    size_t i = 0;
    for (; i + 8 <= len; i += 8) {
        uint64_t m = 0;
        for (int k = 0; k < 8; k++) m |= (uint64_t)in[i + k] << (8 * k);
        v3 ^= m; SIPROUND; SIPROUND; v0 ^= m;
    }
    for (int k = 0; i + k < len; k++) b |= (uint64_t)in[i + k] << (8 * k);
    v3 ^= b; SIPROUND; SIPROUND; v0 ^= b;
    v2 ^= 0xff; SIPROUND; SIPROUND; SIPROUND; SIPROUND;
    return v0 ^ v1 ^ v2 ^ v3;
}

static void flags_text(int fl, char *out) {
    char *p = out;
    if (fl & SCORE_TRICKS) *p++ = 'T';
    if (fl & SCORE_FAST) *p++ = 'R';
    if (fl & SCORE_VERSION) *p++ = 'V';
    if (p == out) *p++ = '-';
    *p = 0;
}

/* "versión;puntos;nivel;fecha;marcas;nombre;firma" */
static void format_line(const score_t *s, char *out, size_t n) {
    char fl[8];
    flags_text(s->flags, fl);
    int k = snprintf(out, n, "%s;%u;%d;%s;%s;%s", s->version, s->score, s->level, s->date, fl, s->name);
    snprintf(out + k, n - (size_t)k, ";%016llx", (unsigned long long)siphash((const uint8_t *)out, (size_t)k));
}

static int parse_line(char *line, score_t *s, int need_sig) {
    line[strcspn(line, "\r\n")] = 0;
    char *sig = strrchr(line, ';');
    if (need_sig) {
        if (!sig || strlen(sig + 1) != 16) return 0;
        unsigned long long want = strtoull(sig + 1, NULL, 16);
        if (siphash((const uint8_t *)line, (size_t)(sig - line)) != want) return 0;
        *sig = 0;
    }
    char fl[8] = "";
    memset(s, 0, sizeof *s);
    if (sscanf(line, "%15[^;];%u;%d;%10[^;];%7[^;];%15[^;]",
               s->version, &s->score, &s->level, s->date, fl, s->name) < 5) return 0;
    for (char *c = fl; *c; c++)
        s->flags |= *c == 'T' ? SCORE_TRICKS : *c == 'R' ? SCORE_FAST : *c == 'V' ? SCORE_VERSION : 0;
    return 1;
}

static void rewrite(void) {
    char tmp[620], line[200];
    snprintf(tmp, sizeof tmp, "%s.tmp", file);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "%s\n", HEADER);
    for (int i = 0; i < n; i++) { format_line(&list[i], line, sizeof line); fprintf(f, "%s\n", line); }
    fclose(f);
    plat_rename(tmp, file);
}

static void load(void) {
    FILE *f = fopen(file, "r");
    n = 0;
    if (!f) return;
    char line[200];
    int signed_file = 0, bad = 0, first = 1;
    while (n < MAX_SCORES && fgets(line, sizeof line, f)) {
        if (first) { first = 0; if (!strncmp(line, HEADER, strlen(HEADER))) { signed_file = 1; continue; } }
        if (line[0] == '#' || line[0] == '\n') continue;
        score_t s;
        if (parse_line(line, &s, signed_file)) list[n++] = s;
        else bad++;
    }
    fclose(f);
    if (bad) fprintf(stderr, "puntuaciones: %d línea(s) con la firma mal, no se tienen en cuenta\n", bad);
    if (!signed_file && n) rewrite();         /* fichero de antes de las firmas: se firma una vez */
}

static void append(const score_t *s) {
    FILE *f = fopen(file, "a");
    if (!f) return;
    fseek(f, 0, SEEK_END);
    long pos = ftell(f);
    if (pos == 0) fprintf(f, "%s\n", HEADER);
    char line[200];
    format_line(s, line, sizeof line);
    fprintf(f, "%s\n", line);
    fclose(f);
}

/* ---- La tabla del propio juego ----
   10 entradas de 7 bytes (4 de puntos en BCD y 3 letras), precedidas por 10
   punteros en orden de puesto. En casi todas las versiones los punteros
   están en $1518 (en gngprot en $1508); se busca en la RAM en vez de fijar la
   dirección: 10 punteros distintos a las 10 entradas que hay justo detrás.
   El port no la toca (se borra al apagar, como en la recreativa): solo mira
   qué iniciales ha puesto el jugador para usarlas en su propia tabla. */

#define GAME_N 10
static int tab = -1;                  /* dirección de los punteros, o -1 */
static uint8_t before[GAME_N * 7];    /* las entradas al empezar la partida */
static char last_name[4] = "---";     /* las últimas iniciales usadas */

static int table_at(const uint8_t *r, int a) {
    int base = a + GAME_N * 2, seen = 0;
    for (int i = 0; i < GAME_N; i++) {
        int p = r[a + 2 * i] << 8 | r[a + 2 * i + 1];
        int k = (p - base) / 7;
        if (p < base || (p - base) % 7 || k >= GAME_N || (seen & 1 << k)) return 0;
        seen |= 1 << k;
    }
    return 1;
}

static int find_table(const uint8_t *r) {
    if (tab >= 0 && table_at(r, tab)) return tab;
    for (int a = 0x0100; a < 0x1f00 - GAME_N * 9; a++)
        if (table_at(r, a)) return a;
    return -1;
}

/* Las iniciales que el jugador puso en la tabla del juego para esta
   puntuación durante esta partida, o 0 si no entró en ella */
static int game_initials(const uint8_t *r, uint32_t score, char *out) {
    if (tab < 0) return 0;
    const uint8_t *e0 = r + tab + GAME_N * 2;
    for (int i = 0; i < GAME_N; i++) {
        const uint8_t *e = e0 + 7 * i;
        if (!memcmp(e, before + 7 * i, 7) || bcd_score(e) != score) continue;
        for (int c = 0; c < 3; c++)
            out[c] = (char)(e[4 + c] >= 32 && e[4 + c] < 127 && e[4 + c] != ';' ? e[4 + c] : ' ');
        out[3] = 0;
        return 1;
    }
    return 0;
}

void scores_init(const char *dir) {
    snprintf(file, sizeof file, "%s/puntuaciones.txt", dir);
    load();
    if (n) snprintf(last_name, sizeof last_name, "%.3s", list[n - 1].name);
}

void scores_flag(int f) { if (active) flags |= f; }
void scores_abort(void) { active = 0; in_transfer = 0; tab = -1; }

static void record(const uint8_t *r, uint32_t score, int level) {
    if (score == 0 || n >= MAX_SCORES) return;
    score_t s = { 0 };
    snprintf(s.version, sizeof s.version, "%s", version_cur()->id);
    s.score = score;
    s.level = level;
    time_t t = time(NULL);
    strftime(s.date, sizeof s.date, "%Y-%m-%d", localtime(&t));
    s.flags = flags;
    char nm[4];
    if (game_initials(r, score, nm)) snprintf(last_name, sizeof last_name, "%s", nm);
    snprintf(s.name, sizeof s.name, "%s", last_name);
    /* solo si entra entre las 10 mejores de esa placa */
    const score_t *l[GAME_N];
    int k = scores_list(s.version, l, GAME_N);
    if (k == GAME_N && l[GAME_N - 1]->score >= score) return;
    list[n] = s;
    last_index = n++;
    append(&s);
}

/* Lo ya apuntado en esta partida, para no repetirlo al final */
static uint32_t done_score[2];
static int done_mask, prev_sub;

static void record_player(const uint8_t *r, int p, uint32_t score, int level) {
    if ((done_mask & (1 << p)) && done_score[p] == score) return;
    record(r, score, level);
    done_mask |= 1 << p;
    done_score[p] = score;
}

void scores_frame(int fast, int transfer) {
    const uint8_t *r = board.ram;
    if (!version_is_gng()) return;        /* la tabla y las variables son de Ghosts'n Goblins */
    int playing = r[RAM_MODE] == MODE_GAME && r[RAM_PLAYING] == 1;
    if (transfer) {                       /* arrancando otra versión: la partida sigue */
        if (active) { in_transfer = 1; flags |= SCORE_VERSION; }
        tab = -1;
        return;
    }
    if (in_transfer) {                    /* la versión nueva ya está jugando */
        if (playing) {
            in_transfer = 0;
            tab = find_table(r);
            if (tab >= 0) memcpy(before, r + tab + GAME_N * 2, sizeof before);
        }
        return;
    }
    if (!active) {
        if (!playing) return;
        active = 1;
        flags = dbg.start_level ? SCORE_TRICKS : 0;
        players = r[RAM_TWO_PLAYERS] ? 2 : 1;
        last_index = -1;
        done_mask = 0;
        prev_sub = r[RAM_SUBSTATE];
        tab = find_table(r);
        if (tab >= 0) memcpy(before, r + tab + GAME_N * 2, sizeof before);
    }
    if (playing) {
        if (dbg.inf_lives || dbg.freeze_time || dbg.god || dbg.free_cam) flags |= SCORE_TRICKS;
        if (fast) flags |= SCORE_FAST;
    }
    int cur = r[RAM_CURRENT_PLAYER] & 1;
    /* Game over: $05 pasa por 2 (meter la entrada en la tabla del juego), 3
       (escribir las iniciales) y 4 (pantalla de continuar). Al llegar a la de
       continuar las iniciales ya están puestas: se apunta ahí, por si se sale
       del juego o se reinicia durante la cuenta atrás. */
    if (r[RAM_MODE] == MODE_GAME) {
        int sub = r[RAM_SUBSTATE];
        if (sub == SUB_CONTINUE && prev_sub != SUB_CONTINUE)
            record_player(r, cur, bcd_score(r + RAM_SCORE), (r[RAM_LEVEL] & 7) + 1);
        prev_sub = sub;
        return;
    }
    /* Fin de la partida (sale del modo partida): lo que quede sin apuntar,
       p. ej. el otro jugador en una partida a dos */
    active = 0;
    record_player(r, cur, bcd_score(r + RAM_SCORE), (r[RAM_LEVEL] & 7) + 1);
    if (players > 1)
        record_player(r, cur ^ 1, bcd_score(r + RAM_SCORE + RAM_OTHER), (r[RAM_LEVEL + RAM_OTHER] & 7) + 1);
}

/* ---- consulta ---- */

static int by_score(const void *a, const void *b) {
    const score_t *x = *(const score_t *const *)a, *y = *(const score_t *const *)b;
    if (x->score != y->score) return x->score < y->score ? 1 : -1;
    return strcmp(x->date, y->date);      /* a igualdad, la más antigua primero */
}

int scores_list(const char *version, const score_t **out, int max) {
    static const score_t *tmp[MAX_SCORES];
    int k = 0;
    for (int i = 0; i < n; i++)
        if (!version || !strcmp(list[i].version, version)) tmp[k++] = &list[i];
    qsort(tmp, (size_t)k, sizeof tmp[0], by_score);
    if (k > max) k = max;
    for (int i = 0; i < k; i++) out[i] = tmp[i];
    return k;
}

const score_t *scores_last(int *position) {
    if (last_index < 0) return NULL;
    const score_t *s = &list[last_index];
    if (position) {
        int pos = 1;
        for (int i = 0; i < n; i++)
            if (!strcmp(list[i].version, s->version) && list[i].score > s->score) pos++;
        *position = pos;
    }
    return s;
}
