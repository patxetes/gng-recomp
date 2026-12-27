/*
 * achievements.c - Achievements: detection, file, notice and menu page.
 *
 * Detection only reads the RAM of the game after each frame, so the game is the
 * same with and without it. The addresses are the same in all versions but the
 * prototype, which has no ending and other object tables: it has no achievements.
 *
 * In a two player game each player has their own state: the game swaps the block
 * $60-$8F when the turn changes.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "achievements.h"
#include "ach_launcher.h"
#include "debug.h"
#include "gamevars.h"
#include "lang.h"
#include "menu.h"
#include "platform.h"
#include "replay.h"
#include "runtime.h"
#include "sign.h"
#include "version.h"
#include "video.h"

/* ---- List ---- */

enum { A_SUPERBOY, A_SUPERMAN, A_FIRE, A_CLOCK, A_REARMOR, A_BONUS, A_FROG, A_BOTHBONUS, A_BIGMEN, A_NAKED,
       A_ARREMER, A_PHOTO, A_ARSENAL, A_ALMOST, A_SPENDER, A_NOSHIELD, A_ONECREDIT, A_LOOP1, A_LOOP2,
       A_CHEATER, A_TOOLATE, A_RICH, A_COUNT };

enum { L_EN, L_ES, L_RU, L_COUNT };

/* id: name in the file, never change it. Descriptions: two lines of 32 letters at most.
   The texts are here, and not with the others in lang/, while this is not announced */
static const struct { const char *id, *title; int extra; const char *text[L_COUNT][2]; } list[A_COUNT] = {
    [A_SUPERBOY] = { "superboy", "STAYIN' ALIVE", 0, {
        { "FINISH LEVEL 1 WITH ARMOUR", "AND WITHOUT LOSING A LIFE" },
        { "ACABA EL NIVEL 1 CON ARMADURA", "Y SIN PERDER NINGUNA VIDA" },
        { "ПРОЙДИ УРОВЕНЬ 1 В ДОСПЕХАХ,", "НЕ ПОТЕРЯВ НИ ОДНОЙ ЖИЗНИ" } } },
    [A_SUPERMAN] = { "superman", "IRON MAN", 0, {
        { "THE SAME IN ANY LEVEL", "FROM THE SECOND ONE ON" },
        { "LO MISMO EN CUALQUIER NIVEL", "A PARTIR DEL SEGUNDO" },
        { "ТО ЖЕ САМОЕ НА ЛЮБОМ УРОВНЕ,", "НАЧИНАЯ СО ВТОРОГО" } } },
    [A_FIRE] = { "firemaster", "FIRESTARTER", 0, {
        { "FINISH A LEVEL", "CARRYING THE TORCH" },
        { "ACABA UN NIVEL", "LLEVANDO EL FUEGO" },
        { "ЗАКОНЧИ УРОВЕНЬ", "С ФАКЕЛОМ В РУКАХ" } } },
    [A_CLOCK] = { "puppets", "MASTER OF PUPPETS", 0, {
        { "MAKE THE CLOCK", "GO PAST ZERO" },
        { "HAZ QUE EL RELOJ", "PASE DE CERO" },
        { "ЗАСТАВЬ ЧАСЫ", "ПЕРЕЙТИ ЧЕРЕЗ НОЛЬ" } } },
    [A_REARMOR] = { "rearmored", "SHARP DRESSED MAN", 0, {
        { "MAKE A SUIT OF ARMOUR FALL", "AND PICK IT UP" },
        { "HAZ CAER UNA ARMADURA", "Y CÓGELA" },
        { "СДЕЛАЙ ТАК, ЧТОБЫ УПАЛИ", "ДОСПЕХИ, И ПОДБЕРИ ИХ" } } },
    [A_BONUS] = { "bonus", "PENNIES FROM HEAVEN", 0, {
        { "MAKE A HIDDEN BONUS FALL", "" },
        { "HAZ CAER UN BONUS OCULTO", "" },
        { "СДЕЛАЙ ТАК, ЧТОБЫ УПАЛ", "СКРЫТЫЙ БОНУС" } } },
    [A_FROG] = { "frog", "KISS ME", 0, {
        { "GET TURNED INTO A FROG", "" },
        { "QUE TE CONVIERTAN EN RANA", "" },
        { "ПРЕВРАТИСЬ В ЛЯГУШКУ", "" } } },
    [A_BOTHBONUS] = { "bothbonus", "MONEY FOR NOTHING", 0, {
        { "MAKE BOTH HIDDEN BONUSES FALL", "IN THE SAME GAME" },
        { "HAZ CAER LOS DOS BONUS OCULTOS", "EN LA MISMA PARTIDA" },
        { "УРОНИ ОБА СКРЫТЫХ БОНУСА", "ЗА ОДНУ ИГРУ" } } },
    [A_BIGMEN] = { "bigmen", "PSYCHO KILLER", 0, {
        { "KILL THE NINE BIG MAN", "OF LEVEL 2 IN ONE LIFE" },
        { "MATA A LOS NUEVE BIG MAN", "DEL NIVEL 2 EN UNA MISMA VIDA" },
        { "УБЕЙ ВСЕХ ДЕВЯТЕРЫХ BIG MAN", "НА УРОВНЕ 2 ЗА ОДНУ ЖИЗНЬ" } } },
    [A_NAKED] = { "naked", "I'M TOO SEXY", 0, {
        { "FINISH A LEVEL", "IN YOUR UNDERPANTS" },
        { "ACABA UN NIVEL", "EN CALZONCILLOS" },
        { "ЗАКОНЧИ УРОВЕНЬ", "В ОДНИХ ТРУСАХ" } } },
    [A_ARREMER] = { "arremer", "RED ALERT", 0, {
        { "KILL THE RED ARREMER", "OF LEVEL 1" },
        { "MATA AL RED ARREMER", "DEL NIVEL 1" },
        { "УБЕЙ RED ARREMER", "НА УРОВНЕ 1" } } },
    [A_PHOTO] = { "photofinish", "THE FINAL COUNTDOWN", 0, {
        { "FINISH A LEVEL WITH LESS", "THAN 10 SECONDS LEFT" },
        { "ACABA UN NIVEL CUANDO QUEDEN", "MENOS DE 10 SEGUNDOS" },
        { "ЗАКОНЧИ УРОВЕНЬ, КОГДА ОСТАЛОСЬ", "МЕНЬШЕ 10 СЕКУНД" } } },
    [A_ARSENAL] = { "arsenal", "MAMBO NO. 5", 0, {
        { "CARRY THE FIVE WEAPONS", "IN THE SAME GAME" },
        { "LLEVA LAS CINCO ARMAS", "EN LA MISMA PARTIDA" },
        { "ПОДЕРЖИ В РУКАХ ВСЕ ПЯТЬ ВИДОВ", "ОРУЖИЯ ЗА ОДНУ ИГРУ" } } },
    [A_ALMOST] = { "almost", "IRONIC", 0, {
        { "DIE WHEN THE ARMOUR HAS FALLEN", "BUT YOU HAVE NOT PICKED IT UP" },
        { "MUERE CON LA ARMADURA CAÍDA", "Y TODAVÍA SIN COGER" },
        { "ПОГИБНИ, КОГДА ДОСПЕХИ УПАЛИ,", "НО ЕЩЁ НЕ ПОДОБРАНЫ" } } },
    [A_SPENDER] = { "spender", "BIG SPENDER", 0, {
        { "SPEND 15 CREDITS", "IN THE SAME GAME" },
        { "GASTA 15 CRÉDITOS", "EN LA MISMA PARTIDA" },
        { "ПОТРАТЬ 15 КРЕДИТОВ", "ЗА ОДНУ ИГРУ" } } },
    [A_NOSHIELD] = { "noshield", "DON'T YOU (FORGET ABOUT ME)", 0, {
        { "REACH THE END", "WITHOUT THE SHIELD / CROSS" },
        { "LLEGA AL FINAL", "SIN EL ESCUDO / CRUCIFIJO" },
        { "ДОЙДИ ДО КОНЦА", "БЕЗ ЩИТА / КРЕСТА" } } },
    [A_ONECREDIT] = { "onecredit", "DON'T STOP ME NOW", 0, {
        { "FINISH THE FIRST LOOP", "WITHOUT CONTINUING" },
        { "TERMINA LA PRIMERA VUELTA", "SIN CONTINUAR" },
        { "ПРОЙДИ ПЕРВЫЙ КРУГ", "БЕЗ ПРОДОЛЖЕНИЙ" } } },
    [A_LOOP1] = { "loop1", "HERE I GO AGAIN", 0, {
        { "FINISH THE FIRST LOOP", "" },
        { "TERMINA LA PRIMERA VUELTA", "" },
        { "ПРОЙДИ ПЕРВЫЙ КРУГ", "" } } },
    [A_LOOP2] = { "loop2", "WE ARE THE CHAMPIONS", 0, {
        { "FINISH THE SECOND LOOP", "" },
        { "TERMINA LA SEGUNDA VUELTA", "" },
        { "ПРОЙДИ ВТОРОЙ КРУГ", "" } } },
    [A_CHEATER] = { "cheater", "YOUR CHEATIN' HEART", 1, {
        { "FINISH BOTH LOOPS", "USING CHEATS" },
        { "TERMINA LAS DOS VUELTAS", "USANDO TRUCOS" },
        { "ПРОЙДИ ОБА КРУГА", "С ЧИТАМИ" } } },
    [A_TOOLATE] = { "toolate", "TOO LITTLE TOO LATE", 1, {
        { "MAKE THE ARMOUR OF THE FOREST", "OF LEVEL 1 FALL" },
        { "HAZ CAER LA ARMADURA DEL BOSQUE", "DEL NIVEL 1" },
        { "УРОНИ ДОСПЕХИ В ЛЕСУ", "НА УРОВНЕ 1" } } },
    [A_RICH] = { "rich", "IF I WERE A RICH MAN", 1, {
        { "PICK UP THE 48 COINS AND BAGS", "IN ONE LOOP" },
        { "COGE LAS 48 MONEDAS Y BOLSAS", "EN UNA VUELTA" },
        { "СОБЕРИ 48 МОНЕТ И МЕШКОВ", "ЗА ОДИН КРУГ" } } },
};
/* Tables of records */
enum { T_SCORE, T_TIME, T_COUNT };
static const struct { const char *title, *rule[L_COUNT]; } tables[T_COUNT] = {
    [T_SCORE] = { "THE WINNER TAKES IT ALL",
        { "NO CHEATS, NORMAL OR HARDER", "SIN TRUCOS, EN NORMAL O MÁS", "БЕЗ ЧИТОВ, НЕ НА ЛЁГКОМ" } },
    [T_TIME] = { "BORN TO RUN",
        { "LEVEL 1 WITHOUT DYING, NORMAL+", "NIVEL 1 SIN MORIR, NORMAL O MÁS", "УРОВЕНЬ 1 БЕЗ СМЕРТЕЙ" } },
};

enum { S_LABEL, S_HELP, S_UNLOCKED, S_CHEATED, S_EXTRA, S_LOCKED, S_TRICKS, S_FAST, S_VERSION, S_BACK, S_RECORDS, S_RECORDS_HELP, S_ENTER, S_TABLES, S_LEVEL, S_COUNT };
static const char *const texts[S_COUNT][L_COUNT] = {
    [S_LABEL] = { "ACHIEVEMENTS", "LOGROS", "ДОСТИЖЕНИЯ" },
    [S_HELP] = { "WHAT YOU HAVE DONE SO FAR", "LO QUE LLEVAS CONSEGUIDO", "ЧТО УЖЕ СДЕЛАНО" },
    [S_UNLOCKED] = { "ACHIEVEMENT UNLOCKED", "LOGRO CONSEGUIDO", "ДОСТИЖЕНИЕ ПОЛУЧЕНО" },
    [S_CHEATED] = { "UNLOCKED WITH CHEATS", "LOGRO CON TRUCOS", "ПОЛУЧЕНО С ЧИТАМИ" },
    [S_EXTRA] = { "EXTRA", "EXTRA", "ДОПОЛН." },
    [S_LOCKED] = { "NOT YET", "TODAVÍA NO", "ЕЩЁ НЕТ" },
    [S_TRICKS] = { "USING CHEATS", "USANDO TRUCOS", "С ЧИТАМИ" },
    [S_FAST] = { "FAST PROCESSOR", "PROCESADOR RÁPIDO", "БЫСТРЫЙ ПРОЦЕССОР" },
    [S_VERSION] = { "VERSION CHANGED", "CAMBIO DE VERSIÓN", "СМЕНА ВЕРСИИ" },
    [S_BACK] = { "ESC BACK", "ESC VOLVER", "ESC НАЗАД" },
    [S_RECORDS] = { "RECORDS", "RÉCORDS", "РЕКОРДЫ" },
    [S_RECORDS_HELP] = { "BEST SCORES AND TIMES", "MEJORES PUNTUACIONES Y TIEMPOS", "ЛУЧШИЕ ОЧКИ И ВРЕМЯ" },
    [S_ENTER] = { "ENTER OPEN", "INTRO ENTRAR", "ENTER ОТКРЫТЬ" },
    [S_TABLES] = { "ESC BACK   < > TABLE", "ESC VOLVER   < > TABLA", "ESC НАЗАД   < > ТАБЛИЦА" },
    [S_LEVEL] = { "LEVEL", "NIVEL", "УРОВЕНЬ" },
};
static int lang_col(void) {
    const char *l = lang_code(lang_current());
    return !strcmp(l, "es") ? L_ES : !strcmp(l, "ru") ? L_RU : L_EN;
}
static const char *txt(int id) { return texts[id][lang_col()]; }

/* ---- File: logros.txt, next to the high scores ----
   A;id;date;version;flags;signature       an achievement
   T;level1;frames;date;version;flags;signature        a time of level 1
   S;score;points;level;date;version;flags;initials;signature
                                                       a score (one per credit)
   Flags: T cheats or a loaded state, R fast processor, V version changed during the
   game; - none. Those with T are in red and out of the count, until they are done
   without cheats. R and V only say how it was: they count the same. The fast processor
   does not make the game easier: measured, the original never skips a step of the
   game, it only draws late at times. A recording taken over unlocks nothing. */

#define F_TRICK   1
#define F_FAST    2
#define F_VERSION 4
#define HEADER "# gng-recomp: achievements v1 (each line is signed; if changed, it no longer counts)"

typedef struct { int done, flags; char date[11], version[16]; } got_t;

int ach_on;
static int notify_on;
static char file[600];
static got_t got[A_COUNT];

/* The ten best of each table, the first one the best */
#define NRECORDS 10
typedef struct { unsigned value; int level; char name[4]; got_t g; } record_t;
static record_t records[T_COUNT][NRECORDS];
static int nrecords[T_COUNT];

/* Puts it in its place; 0 if it does not get in. The older one goes first in a tie */
static int record_add(int t, const record_t *r) {
    record_t *l = records[t];
    int i = 0;
    while (i < nrecords[t] && (t == T_TIME ? l[i].value <= r->value : l[i].value >= r->value)) i++;
    if (i == NRECORDS) return 0;
    if (nrecords[t] < NRECORDS) nrecords[t]++;
    memmove(l + i + 1, l + i, (size_t)(nrecords[t] - 1 - i) * sizeof *l);
    l[i] = *r;
    return 1;
}

static void put_line(FILE *f, const char *line) {
    fprintf(f, "%s;%016llx\n", line, (unsigned long long)sign_text(line, strlen(line)));
}

static const char *flags_text(int fl) {
    static const char *const t[] = { "-", "T", "R", "TR", "V", "TV", "RV", "TRV" };
    return t[fl & 7];
}

static int flags_read(const char *t) {
    return (strchr(t, 'T') ? F_TRICK : 0) | (strchr(t, 'R') ? F_FAST : 0) | (strchr(t, 'V') ? F_VERSION : 0);
}

static void save(void) {
    char tmp[620], line[160];
    snprintf(tmp, sizeof tmp, "%s.tmp", file);
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "%s\n", HEADER);
    for (int i = 0; i < A_COUNT; i++) {
        const got_t *g = &got[i];
        if (!g->done) continue;
        snprintf(line, sizeof line, "A;%s;%s;%s;%s", list[i].id, g->date, g->version, flags_text(g->flags));
        put_line(f, line);
    }
    for (int i = 0; i < nrecords[T_TIME]; i++) {
        const record_t *r = &records[T_TIME][i];
        snprintf(line, sizeof line, "T;level1;%u;%s;%s;%s", r->value, r->g.date, r->g.version, flags_text(r->g.flags));
        put_line(f, line);
    }
    for (int i = 0; i < nrecords[T_SCORE]; i++) {
        const record_t *r = &records[T_SCORE][i];
        snprintf(line, sizeof line, "S;score;%u;%d;%s;%s;%s;%s", r->value, r->level, r->g.date, r->g.version,
                 flags_text(r->g.flags), r->name);
        put_line(f, line);
    }
    int bad = ferror(f);
    if (fclose(f) || bad) { remove(tmp); return; }
    plat_rename(tmp, file);
}

static char last_name[4] = "---";

static void load(void) {
    char last_date[11] = "";
    FILE *f = fopen(file, "r");
    if (!f) return;
    char line[200];
    int bad = 0;
    while (fgets(line, sizeof line, f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (!line[0] || line[0] == '#') continue;
        char *sig = strrchr(line, ';'), id[16], fl[8] = "-";
        got_t g = { .done = 1 };
        record_t r = { 0 };
        if (!sig || strtoull(sig + 1, NULL, 16) != sign_text(line, (size_t)(sig - line))) { bad++; continue; }
        *sig = 0;
        if (sscanf(line, "A;%15[^;];%10[^;];%15[^;];%7s", id, g.date, g.version, fl) == 4) {
            g.flags = flags_read(fl);
            for (int i = 0; i < A_COUNT; i++) if (!strcmp(id, list[i].id)) got[i] = g;
        } else if (sscanf(line, "T;level1;%u;%10[^;];%15[^;];%7s", &r.value, g.date, g.version, fl) >= 3) {
            g.flags = flags_read(fl);
            r.g = g;
            record_add(T_TIME, &r);
        } else if (sscanf(line, "S;score;%u;%d;%10[^;];%15[^;];%7[^;];%3[^;]", &r.value, &r.level, g.date, g.version,
                          fl, r.name) == 6) {
            g.flags = flags_read(fl);
            r.g = g;
            record_add(T_SCORE, &r);
            /* the last initials used, for a score that does not get into the table of the game */
            if (strcmp(g.date, last_date) > 0) {
                snprintf(last_date, sizeof last_date, "%s", g.date);
                snprintf(last_name, sizeof last_name, "%s", r.name);
            }
        }
    }
    fclose(f);
    if (bad) fprintf(stderr, "achievements: %d line(s) with a wrong signature, ignored\n", bad);
}

static void stamp(got_t *g, int flags) {
    time_t t = time(NULL);
    g->done = 1;
    g->flags = flags;
    strftime(g->date, sizeof g->date, "%Y-%m-%d", localtime(&t));
    snprintf(g->version, sizeof g->version, "%s", version_cur()->id);
}

/* ---- Notice ---- */

#define C_RED   0xFF5040
#define C_GREEN 0x60FF60
#define NOTICE_FRAMES 240
static int queue[A_COUNT], nqueue, notice_left;

static uint32_t told;                   /* bits: sent to the launcher in this session */

/* Only the official versions count in the launcher: one of the bootlegs is harder. In
   the others everything stays here, with our own notice and page */
static int official(const char *id) {
    return strncmp(id, "gngbl", 5) && strcmp(id, "makaimurbbl") && strcmp(id, "gngprot");
}
static int unofficial;                  /* the current game has gone through one of those */

static void unlock(int a, int flags) {
    if (!unofficial && !(told & 1u << a)) {
        told |= 1u << a;
        ach_link_event(list[a].id);
    }
    if (a == A_CHEATER) flags &= ~F_TRICK;      /* here cheating is the point */
    /* one got with cheats is replaced when it is done without them */
    if (got[a].done && (!(got[a].flags & F_TRICK) || (flags & F_TRICK))) return;
    stamp(&got[a], flags);
    save();
    printf("%s: %s\n", txt(flags & F_TRICK ? S_CHEATED : S_UNLOCKED), list[a].title);
    int waiting = 0;
    for (int i = 0; i < nqueue; i++) waiting |= queue[i] == a;
    if (notify_on && !waiting && (unofficial || !ach_link_active())) {
        if (!nqueue) notice_left = NOTICE_FRAMES;
        queue[nqueue++] = a;
    }
}

static void notice_frame(void) {
    if (!nqueue || --notice_left > 0) return;
    memmove(queue, queue + 1, (size_t)--nqueue * sizeof queue[0]);
    notice_left = NOTICE_FRAMES;
}

static void center(uint32_t *fb, int row, const char *s, uint32_t rgb) {
    video_text(fb, (32 - video_text_len(s)) / 2, row, s, rgb);
}

void ach_draw_notice(uint32_t *fb) {
    if (!nqueue) return;
    int tricks = got[queue[0]].flags & F_TRICK;
    uint32_t color = tricks ? C_RED : 0xF0C020;
    for (int y = 34; y < 70; y++)
        for (int x = 8; x < SCREEN_W - 8; x++) {
            int edge = y == 34 || y == 69 || x == 8 || x == SCREEN_W - 9;
            fb[y * SCREEN_W + x] = edge ? color : 0x181038;
        }
    center(fb, 5, txt(tricks ? S_CHEATED : S_UNLOCKED), color);
    center(fb, 7, list[queue[0]].title, 0xFFFFFF);
}

/* ---- Detection ---- */

#define NBIGMEN  9
#define NCOINS   48                     /* 25 coins and 23 bags in levels 1-6 */
#define NOBJECTS 30
#define NENEMIES 40
#define CLASS_ARREMER 0x05
#define CLASS_BIGMAN  0x0A
#define FOREST_X 2416                   /* spot of the armour in the forest of level 1 */

typedef struct {
    int credits;                        /* spent: starting and each continue */
    int weapons;                        /* bits: weapons carried */
    int bonuses;                        /* bits: levels whose hidden bonus has fallen */
    int deaths;                         /* in this level */
    int bigmen;                         /* bits: killed in this life, in this level */
    int timing; unsigned frames;        /* level 1, from the beginning */
    uint32_t coins[6];                  /* taken in this loop: bits by place in the list, per level */
    int ended, end_naked, end_weapon;   /* the level is finished, and how */
    unsigned end_time;
} player_t;

/* What has to be compared with the previous frame */
typedef struct {
    uint8_t mode, sub, phase, step, player, level, loop, lives, naked, arthur;
    unsigned time;
    int armour_down;                    /* an armour has fallen and is still there */
    uint8_t object[NOBJECTS], enemy[NENEMIES];  /* states */
} snap_t;

static player_t pl[2];
static snap_t prev;
static const char *trick = "cheats";     /* why the game has F_TRICK, for the launcher */
static int easy;                        /* played in easy at some point: not for the tables */
static int active, flags, moved, replayed, blow_seen, blow_armour;
static uint32_t last_frame;
static int bigman_of[NENEMIES];         /* slot -> which one (0-8), or -1 */

static void take_snap(snap_t *s, const uint8_t *r) {
    s->mode = r[RAM_MODE]; s->sub = r[RAM_SUB]; s->phase = r[RAM_PHASE]; s->step = r[RAM_STEP];
    s->player = r[RAM_PLAYER] & 1; s->level = r[RAM_LEVEL]; s->loop = r[RAM_LOOP]; s->lives = r[RAM_LIVES];
    s->naked = r[RAM_NAKED]; s->arthur = r[RAM_ARTHUR] ? r[RAM_ARTHUR + 3] : 0;
    s->time = (unsigned)(r[RAM_TIME] << 8 | r[RAM_TIME + 1]);
    s->armour_down = r[RAM_DROPPED] && r[RAM_DROPPED + 2] == 0 && r[RAM_DROPPED + 3] < 2;
    for (int i = 0; i < NOBJECTS; i++) s->object[i] = r[RAM_OBJECTS + 32 * i] ? r[RAM_OBJECTS + 32 * i + 3] : 0;
    for (int i = 0; i < NENEMIES; i++) s->enemy[i] = r[RAM_ENEMIES + 48 * i] ? r[RAM_ENEMIES + 48 * i + 3] : 0;
}

static int supported(void) { return version_is_gng() && strcmp(version_cur()->id, "gngprot"); }

/* The list of enemies is always filled in the same order: right after loading
   the level, each Big Man is known by its place among them */
static void find_bigmen(const uint8_t *r) {
    int k = 0;
    for (int i = 0; i < NENEMIES; i++) {
        const uint8_t *e = r + RAM_ENEMIES + 48 * i;
        bigman_of[i] = e[0] && e[21] == CLASS_BIGMAN && k < NBIGMEN ? k++ : -1;
    }
}

static void new_level(player_t *p) {
    p->deaths = p->bigmen = p->ended = p->timing = 0;
}

/* The level has been finished with what p->end_* says */
static void level_done(player_t *p, int level) {
    if (!p->ended) return;
    if (!p->end_naked && !p->deaths) unlock(level == 0 ? A_SUPERBOY : A_SUPERMAN, flags);
    if (p->end_naked) unlock(A_NAKED, flags);
    if (p->end_weapon == 0) unlock(A_FIRE, flags);
    if (p->end_time < 10) unlock(A_PHOTO, flags);
}

static void level1_time(player_t *p) {
    if (!p->timing) return;
    p->timing = 0;
    if ((flags & F_TRICK) || easy || p->deaths) return;
    record_t t = { .value = p->frames, .level = 1 };
    if (!unofficial) ach_link_board(BOARD_TIME, (int)(p->frames * 1000 / 59.637 + 0.5));
    stamp(&t.g, flags);
    if (record_add(T_TIME, &t)) save();
}

/* The table of the game itself: 10 pointers in $1518 and, after them, entries of 7
   bytes (score in BCD and three initials) */
#define GAME_TABLE 0x1518
static uint8_t game_table[70];          /* the entries when the game started */

static unsigned bcd(const uint8_t *b) {
    unsigned v = 0;
    for (int i = 0; i < 4; i++) v = v * 100 + (unsigned)((b[i] >> 4) * 10 + (b[i] & 15));
    return v;
}

/* Game over, with the initials already written: one score per credit */
static void score_done(const uint8_t *r, int level) {
    record_t t = { .value = bcd(r + RAM_SCORE), .level = level + 1 };
    if ((flags & F_TRICK) || easy || !t.value) return;
    if (!unofficial) ach_link_board(BOARD_SCORE, (int)t.value);
    for (int i = 0; i < 10; i++) {
        const uint8_t *e = r + GAME_TABLE + 20 + 7 * i;
        if (bcd(e) != t.value || !memcmp(e, game_table + 7 * i, 7)) continue;
        for (int k = 0; k < 3; k++) last_name[k] = e[4 + k] >= 32 && e[4 + k] < 127 && e[4 + k] != ';' ? (char)e[4 + k] : ' ';
    }
    snprintf(t.name, sizeof t.name, "%s", last_name);
    stamp(&t.g, flags);
    if (record_add(T_SCORE, &t)) save();
}

/* The list of objects, too, is always filled in the same order when loading a level */
static void coin_taken(player_t *p, int level, int slot) {
    if (level > 5) return;              /* the one of level 7 is out of reach */
    p->coins[level] |= 1u << slot;
    int n = 0;
    for (int l = 0; l < 6; l++)
        for (uint32_t b = p->coins[l]; b; b &= b - 1) n++;
    if (n == NCOINS) unlock(A_RICH, flags);
}

/* Invisible spots, coins and bags: class 0 in the list of objects. The kind says
   which: 0 armour, 1 bonus, 2 coin, 3 bag. State 2: Arthur has just got there */
static void check_objects(player_t *p, const uint8_t *r, const snap_t *now) {
    for (int i = 0; i < NOBJECTS; i++) {
        if (now->object[i] != 2 || prev.object[i] == 2) continue;
        const uint8_t *o = r + RAM_OBJECTS + 32 * i;
        int x = o[6] << 8 | o[7];
        if (o[21] != 0) continue;
        if (o[2] == 0 && now->naked && now->level == 0 && x == FOREST_X) unlock(A_TOOLATE, flags);
        if (o[2] == 1) {
            unlock(A_BONUS, flags);
            p->bonuses |= 1 << now->level;
            if ((p->bonuses & 5) == 5) unlock(A_BOTHBONUS, flags);
        }
        if (o[2] == 2 || o[2] == 3) coin_taken(p, now->level, i);
    }
}

static void check_enemies(player_t *p, const uint8_t *r, const snap_t *now) {
    for (int i = 0; i < NENEMIES; i++) {
        if (now->enemy[i] != 2 || prev.enemy[i] == 2) continue;
        const uint8_t *e = r + RAM_ENEMIES + 48 * i;
        if (now->level == 0 && e[21] == CLASS_ARREMER) unlock(A_ARREMER, flags);
        if (now->level == 1 && e[21] == CLASS_BIGMAN && bigman_of[i] >= 0) {
            p->bigmen |= 1 << bigman_of[i];
            if (p->bigmen == (1 << NBIGMEN) - 1) unlock(A_BIGMEN, flags);
        }
    }
}

void ach_trick(void) { if (ach_on && active) flags |= F_TRICK; }

void ach_frame(int fast, int transfer) {
    if (!ach_on) return;
    const uint8_t *r = board.ram;
    notice_frame();
    if (transfer) { if (active) { flags |= F_VERSION; moved = 1; } return; }
    if (!supported()) { active = 0; return; }
    snap_t now;
    take_snap(&now, r);
    int game = now.mode == MODE_GAME;
    /* a game that comes from a recording is nobody's: nothing until the next one */
    if (rec_mode == REC_PLAYING) replayed = 1;
    else if (!game) replayed = 0;
    if (replayed) { active = 0; return; }
    /* The board has jumped: state loaded, reset, version changed, end of a
       recording. Nothing can be compared with the previous frame */
    int jump = board.frame != last_frame + 1;
    last_frame = board.frame;
    if (jump) {
        if (game && now.sub >= 1 && r[RAM_PLAYING] == 1) {
            if (!active) { memset(pl, 0, sizeof pl); pl[0].credits = pl[1].credits = 1; flags = unofficial = 0; }
            if (!moved) {
                flags |= F_TRICK;
                trick = "save_state";
                ach_link_state_loaded();
            }
            active = 1;
            for (int i = 0; i < 2; i++) { pl[i].timing = pl[i].ended = 0; pl[i].deaths++; }
            for (int i = 0; i < NENEMIES; i++) bigman_of[i] = -1;
        } else active = 0;
        moved = blow_seen = 0;
        prev = now;
        return;
    }
    if (game && now.sub == 1 && prev.sub == 0) {        /* game started */
        memset(pl, 0, sizeof pl);
        pl[0].credits = pl[1].credits = 1;
        active = 1;
        flags = dbg.start_level ? F_TRICK : 0;
        trick = "cheats";
        unofficial = 0;
        easy = 0;
        memcpy(game_table, r + GAME_TABLE + 20, sizeof game_table);
        blow_seen = 0;
        prev = now;
        return;
    }
    if (!game) active = 0;
    if (!active) { prev = now; return; }
    if (dbg.inf_lives || dbg.freeze_time || dbg.god || dbg.free_cam || dbg.force_weapon >= 0 ||
        (dbg.start_level && !r[RAM_INTRO_DONE]) || (version_cur()->invincible && !(board.dsw2 & 0x80)))
        flags |= F_TRICK;
    if (flags & F_TRICK) ach_link_casual(trick);
    if (fast) flags |= F_FAST;
    if (!official(version_cur()->id)) unofficial = 1;
    if ((board.dsw2 & 0x60) == 0x40) easy = 1;
    if (now.player != prev.player) { blow_seen = 0; prev = now; return; }   /* the other player's turn */

    player_t *p = &pl[now.player];
    if (now.sub == 4 && prev.sub != 4) score_done(r, now.level);
    if (now.sub == 4 && prev.sub == 4 && !prev.lives && now.lives) {        /* continue */
        if (++p->credits == 15) unlock(A_SPENDER, flags);
    }
    if (now.sub != 1 || prev.sub != 1) { prev = now; return; }

    /* in the level: playing, or in its end (Arthur can still pick things up, or die) */
    int playing = now.phase == 1 && now.step == 1, was_playing = prev.phase == 1 && prev.step == 1;
    int inside = playing || now.phase == 2, was_inside = was_playing || prev.phase == 2;

    if (playing && !was_inside) {                       /* the level has just been loaded */
        find_bigmen(r);
        blow_seen = p->ended = 0;
        p->timing = now.level == 0 && !r[RAM_CHECKPT] && !p->deaths;
        p->frames = 0;
    }
    if (playing) {
        if (r[RAM_WEAPON] < NUM_WEAPONS) p->weapons |= 1 << r[RAM_WEAPON];
        if (p->weapons == (1 << NUM_WEAPONS) - 1) unlock(A_ARSENAL, flags);
    }
    if (inside && was_inside) {
        p->frames++;
        if (!prev.time && now.time == 0xFFFF && now.arthur != 3) unlock(A_CLOCK, flags);
        if (now.arthur == 4 && prev.arthur != 4 && playing) unlock(A_FROG, flags);
        /* at the end of the level (steps 5 and 6) the armour comes back by itself */
        if (prev.naked && !now.naked && (playing || now.step < 5)) unlock(A_REARMOR, flags);
        /* an armour that falls after the blow does not count for A_ALMOST */
        if (now.arthur != 3) blow_seen = 0;
        else if (prev.arthur != 3) { blow_seen = 1; blow_armour = prev.naked && prev.armour_down; }
        check_objects(p, r, &now);
        check_enemies(p, r, &now);
    }
    if (now.phase == 3 && prev.phase != 3) {            /* life lost */
        if (blow_seen ? blow_armour : prev.naked && prev.armour_down) unlock(A_ALMOST, flags);
        p->deaths++;
        p->bigmen = 0;                                  /* they all come back */
        p->timing = blow_seen = 0;
    }
    /* End of the level: the door has opened (step 3). The last one has no door */
    if (now.phase == 2 && !p->ended && (now.level == 6 || now.step >= 3)) {
        p->ended = 1;
        p->end_naked = now.naked;
        p->end_weapon = r[RAM_WEAPON];
        p->end_time = now.time;
        if (now.level == 0) level1_time(p);
    }
    if (now.loop != prev.loop) {
        if (now.loop == 1 && prev.loop == 0) {
            level_done(p, 6);
            unlock(A_LOOP1, flags);
            if (p->credits == 1) unlock(A_ONECREDIT, flags);
        } else if (now.loop == 2) {
            level_done(p, 6);
            unlock(A_LOOP2, flags);
            if (flags & F_TRICK) unlock(A_CHEATER, flags);
        }
        memset(p->coins, 0, sizeof p->coins);
    }
    if (now.level != prev.level) {
        if (now.level == prev.level + 1) level_done(p, prev.level);
        if (prev.level == 5 && now.level == 4) unlock(A_NOSHIELD, flags);
        new_level(p);
    }
    prev = now;
}

/* ---- Menu page ---- */

#define ROWS 8                          /* visible at once */
#define C_BLUE  0x40A0FF
#define C_DIM   0x909090
static int sel, top;                    /* 0 is the way into the records; then, the achievements */
static int in_records, table, table_sel;

const char *ach_menu_label(void) { return txt(S_LABEL); }
const char *ach_menu_help(void) { return txt(S_HELP); }
void ach_page_open(void) { sel = top = in_records = 0; }

int ach_page_key(int key) {
    if (key == MK_CLOSE) return 0;
    if (in_records) {
        int n = nrecords[table];
        if (key == MK_BACK) in_records = 0;
        else if (key == MK_LEFT || key == MK_RIGHT) { table = (table + 1) % T_COUNT; table_sel = 0; }
        else if ((key == MK_UP || key == MK_DOWN) && n) table_sel = (table_sel + (key == MK_DOWN ? 1 : n - 1)) % n;
        return 1;
    }
    if (key == MK_BACK) return 0;
    if (key == MK_UP || key == MK_DOWN) {
        sel = (sel + (key == MK_DOWN ? 1 : A_COUNT)) % (A_COUNT + 1);
        if (sel < top) top = sel;
        if (sel >= top + ROWS) top = sel - ROWS + 1;
    } else if ((key == MK_OK || key == MK_RIGHT) && sel == 0) {
        in_records = 1;
        table_sel = 0;
    }
    return 1;
}

static void bar(uint32_t *fb, int row) {
    for (int y = row * 8 - 1; y < row * 8 + 9; y++)
        for (int x = 4; x < SCREEN_W - 4; x++) fb[y * SCREEN_W + x] = 0x302070;
}

static void draw_records(uint32_t *fb) {
    char s[96];
    snprintf(s, sizeof s, "< %s >", tables[table].title);
    center(fb, 1, s, C_RED);
    center(fb, 3, tables[table].rule[lang_col()], C_BLUE);
    center(fb, 27, txt(S_TABLES), C_DIM);
    if (!nrecords[table]) { center(fb, 13, txt(S_LOCKED), C_DIM); return; }
    for (int i = 0; i < nrecords[table]; i++) {
        const record_t *r = &records[table][i];
        int row = 5 + 2 * i;
        uint32_t c = i ? 0xFFFFFF : 0xF0C020;
        if (i == table_sel) bar(fb, row);
        snprintf(s, sizeof s, "%2d", i + 1);
        video_text(fb, 1, row, s, c);
        if (table == T_TIME) {
            unsigned cs = (unsigned)(r->value / 59.637 * 100 + 0.5);
            snprintf(s, sizeof s, "%2u:%02u.%02u", cs / 6000, cs / 100 % 60, cs % 100);
            video_text(fb, 7, row, s, c);
        } else {
            snprintf(s, sizeof s, "%s %8u", r->name, r->value);
            video_text(fb, 4, row, s, c);
        }
        video_text(fb, 18, row, r->g.date, c);
        if (r->g.flags) video_text(fb, 29, row, flags_text(r->g.flags), C_DIM);
    }
    /* the selected one: version of the game and, in the scores, level reached */
    const record_t *r = &records[table][table_sel];
    const char *v = r->g.version;
    for (int i = 0; i < gng_nversions; i++) if (!strcmp(gng_versions[i].id, v)) v = tr_version_name(i);
    if (table == T_TIME) snprintf(s, sizeof s, "%s", v);
    else snprintf(s, sizeof s, "%s   %s %d", v, txt(S_LEVEL), r->level);
    center(fb, 25, s, C_GREEN);
}

void ach_page_draw(uint32_t *fb) {
    char s[96];
    if (in_records) { draw_records(fb); return; }
    int n[2] = { 0, 0 }, of[2] = { 0, 0 };
    for (int i = 0; i < A_COUNT; i++) { of[list[i].extra]++; n[list[i].extra] += got[i].done && !(got[i].flags & F_TRICK); }
    center(fb, 1, txt(S_LABEL), C_BLUE);
    snprintf(s, sizeof s, "%d/%d   %s %d/%d", n[0], of[0], txt(S_EXTRA), n[1], of[1]);
    center(fb, 3, s, 0xF0C020);
    for (int k = 0; k < ROWS; k++) {
        int i = top + k - 1, row = 5 + 2 * k;
        if (top + k == sel) bar(fb, row);
        if (i < 0) {
            snprintf(s, sizeof s, "%s  >", txt(S_RECORDS));
            video_text(fb, 3, row, s, sel == 0 ? 0xFFFFFF : C_BLUE);
            continue;
        }
        if (got[i].done) video_text(fb, 1, row, "+", got[i].flags & F_TRICK ? C_RED : C_GREEN);
        video_text(fb, 3, row, list[i].title, got[i].done ? 0xFFFFFF : C_DIM);
    }
    if (sel == 0) {
        center(fb, 22, txt(S_RECORDS_HELP), C_BLUE);
        center(fb, 25, txt(S_ENTER), C_DIM);
        center(fb, 27, txt(S_BACK), C_DIM);
        return;
    }
    const char *const *d = list[sel - 1].text[lang_col()];
    const got_t *g = &got[sel - 1];
    center(fb, 21, d[0], C_BLUE);
    center(fb, 23, d[1], C_BLUE);
    if (!g->done) snprintf(s, sizeof s, "%s", txt(S_LOCKED));
    else snprintf(s, sizeof s, "%s%s%s", g->date, g->flags ? "  " : "",
                  g->flags & F_TRICK ? txt(S_TRICKS) : g->flags == F_FAST ? txt(S_FAST) :
                  g->flags == F_VERSION ? txt(S_VERSION) : g->flags ? flags_text(g->flags) : "");
    center(fb, 25, s, !g->done ? C_DIM : g->flags & F_TRICK ? C_RED : C_GREEN);
    center(fb, 27, txt(S_BACK), C_DIM);
}

void ach_init(const char *dir, int notify) {
    snprintf(file, sizeof file, "%s/logros.txt", dir);
    notify_on = notify;
    ach_on = 1;
    memset(got, 0, sizeof got);
    memset(nrecords, 0, sizeof nrecords);
    nqueue = 0;
    load();
    static int started;
    if (started) return;
    started = 1;
    ach_link_start();
    for (int i = 0; i < A_COUNT; i++) if (got[i].done && official(got[i].version)) ach_link_earlier(list[i].id);
}

int ach_visible(void) { return ach_on && notify_on && (!ach_link_active() || !official(version_cur()->id)); }
void ach_service(void) { if (ach_on) ach_link_frame(); }
void ach_end(void) { if (ach_on) ach_link_end(); }
