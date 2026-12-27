/*
 * achievements.c - Test of src/achievements.c with the real game.
 *
 *   make check-achievements
 *
 * For each version it starts games and puts the board in each situation by writing
 * its RAM (a spot under Arthur, an enemy killed, the door open...). From there the
 * game goes on by itself, and what has been unlocked is compared with what should be.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "achievements.h"
#include "debug.h"
#include "gamevars.h"
#include "replay.h"
#include "runtime.h"
#include "sound.h"
#include "version.h"

static uint8_t *const R = board.ram;
static char dir[300], path[320];
static int failed, safe, fast;

static void frame(int p1, int sys) {
    static int16_t snd[4096];
    board.in_p1 = (uint8_t)~p1;
    board.in_system = (uint8_t)~sys;
    if (safe && R[RAM_MODE] == MODE_GAME) R[0xAD] = 0x40;        /* nothing hurts him */
    board_frame();
    debug_after_frame();
    ach_frame(fast, 0);
    ach_service();
    while (sound_fetch(snd, 2048) == 2048) {}
}
static void run(int n) { while (n--) frame(0, 0); }
static int in_level(void) { return R[RAM_SUB] == 1 && R[RAM_PHASE] == 1 && R[RAM_STEP] == 1; }
static int wait_level(int max) {
    while (max-- && !in_level()) frame(0, 0);
    return in_level();
}

static int has(const char *id) {
    char line[200], key[40];
    FILE *f = fopen(path, "r");
    int r = 0;
    snprintf(key, sizeof key, "%s;", id);
    while (f && fgets(line, sizeof line, f)) if (!strncmp(line + 2, key, strlen(key))) r = strstr(line, ";R;") ? 2 : strstr(line, ";T;") ? 3 : 1;     /* 2 fast processor, 3 cheats */
    if (f) fclose(f);
    return r;
}
static void expect(const char *id, int want) {
    int g = has(id);
    if (g != want) { failed++; printf("  FAIL %s %s: %d, expected %d\n", version_cur()->id, id, g, want); }
}

/* A new game at that level (0-6), in a clean board */
static void start(int level) {
    safe = 1;
    version_reset();
    board.dsw1 = 0xDF; board.dsw2 = 0xFB;
    while (board.frame < 1000) frame(0, 0);
    for (int i = 0; i < 10; i++) frame(0, SYS_COIN1);
    run(60);
    for (int i = 0; i < 10; i++) frame(0, SYS_START1);
    for (int i = 0; i < 4000 && !(R[RAM_MODE] == MODE_GAME && R[RAM_INTRO_DONE] == 1); i++) frame(0, 0);
    R[RAM_LEVEL] = (uint8_t)level;
    if (!wait_level(2000)) { failed++; printf("  FAIL %s: level %d does not start\n", version_cur()->id, level + 1); }
    run(30);
}

static uint8_t *object(int i) { return R + RAM_OBJECTS + 32 * i; }
/* Puts under Arthur the spots of that kind; returns how many */
static int touch(int kind) {
    int n = 0;
    for (int i = 0; i < 30; i++) {
        uint8_t *o = object(i);
        if (!o[0] || o[21] || o[2] != kind || o[3] > 1) continue;
        n++;
        for (int k = 0; k < 80 && o[3] < 2; k++) {
            int cx = o[6] << 8 | o[7], cy = o[9] << 8 | o[10];
            o[1] = 1; o[3] = 1; o[4] = 2;
            memcpy(o + 6, R + 0xA0, 2); memcpy(o + 9, R + 0xA2, 2);
            frame(0, 0);
            if (o[3] < 2) { o[6] = (uint8_t)(cx >> 8); o[7] = (uint8_t)cx; o[9] = (uint8_t)(cy >> 8); o[10] = (uint8_t)cy; }
        }
        run(40);
    }
    return n;
}
/* The enemies of that class, from the first one in the list to the last one (not included) */
static int kill_some(int class, int first, int last) {
    int n = 0, k = 0;
    for (int i = 0; i < 40; i++) {
        uint8_t *e = R + RAM_ENEMIES + 48 * i;
        if (!e[0] || e[21] != class) continue;
        if (k++ < first || k > last) continue;
        e[0] = (uint8_t)(e[0] << 1); e[3] = 2; e[4] = e[5] = 0;     /* as the game does (efe0) */
        n++;
        run(5);
    }
    return n;
}
static int kill(int class) { return kill_some(class, 0, 40); }
static void open_door(int naked, int weapon, int time) {
    R[RAM_NAKED] = (uint8_t)naked; R[RAM_WEAPON] = (uint8_t)weapon;
    R[RAM_TIME] = 0; R[RAM_TIME + 1] = (uint8_t)time;
    R[RAM_PHASE] = 2; R[RAM_STEP] = 3; R[0x0E] = 0;
    run(400);
}
static void blow(void) {                /* f145 */
    safe = 0; R[0xAD] = 0;
    R[RAM_ARTHUR] = (uint8_t)(R[RAM_ARTHUR] << 1);
    R[RAM_ARTHUR + 3] = 3; R[RAM_ARTHUR + 4] = R[RAM_ARTHUR + 5] = 0;
}

static void test(const char *id) {
    if (version_select(id) < 0) { failed++; return; }
    remove(path);
    ach_init(dir, 0);
    int before = failed;

    /* time out: dying is not going past zero */
    start(0);
    R[RAM_TIME] = 0; R[RAM_TIME + 1] = 2; safe = 0;
    run(400);
    expect("puppets", 0);

    /* first level clean, with the torch; then the second one, naked */
    start(0);
    expect("firemaster", 0);
    open_door(0, 0, 60);
    expect("superboy", 1); expect("firemaster", 1); expect("level1", 1);
    expect("superman", 0); expect("naked", 0); expect("photofinish", 0);
    if (!wait_level(2000) || R[RAM_LEVEL] != 1) { failed++; printf("  FAIL %s: no level 2\n", id); }
    run(30);
    open_door(1, 1, 60);
    expect("naked", 1); expect("superman", 0);
    wait_level(2000); run(30);
    open_door(0, 1, 9);
    expect("superman", 1); expect("photofinish", 1);

    /* things of level 1 */
    start(0);
    kill(0x05);
    expect("arremer", 1);
    touch(1);
    expect("bonus", 1); expect("bothbonus", 0);
    touch(0);                                   /* with armour nothing falls */
    expect("rearmored", 0); expect("toolate", 0);
    R[RAM_NAKED] = 1;
    for (int w = 0; w < 5; w++) { R[RAM_WEAPON] = (uint8_t)w; run(2); if (w == 3) expect("arsenal", 0); }
    expect("arsenal", 1);

    /* armour: pick it up */
    start(0);
    R[RAM_NAKED] = 1;
    touch(0);
    if (!R[RAM_DROPPED]) { failed++; printf("  FAIL %s: no armour falls\n", id); }
    expect("rearmored", 0);
    for (int i = 0; i < 200 && R[RAM_NAKED]; i++) {
        memcpy(R + RAM_DROPPED + 6, R + 0xA0, 2); memcpy(R + RAM_DROPPED + 9, R + 0xA2, 2); R[RAM_DROPPED + 1] = 1;
        frame(0, 0);
    }
    expect("rearmored", 1); expect("almost", 0);

    /* armour: die before picking it up. The other way round does not count */
    start(0);
    R[RAM_NAKED] = 1; blow(); run(3); touch(0); run(400);
    expect("almost", 0);
    start(0);
    R[RAM_NAKED] = 1; touch(0); blow(); run(400);
    expect("almost", 1);

    /* frog, and the clock with it */
    start(2);
    R[RAM_ARTHUR + 3] = 4; R[RAM_ARTHUR + 4] = R[RAM_ARTHUR + 5] = 0;       /* f57d */
    run(20);
    expect("frog", 1);
    R[RAM_TIME] = 0; R[RAM_TIME + 1] = 1;
    for (int i = 0; i < 400; i++) {
        frame(0, 0);
        if (!R[RAM_TIME] && !R[RAM_TIME + 1]) { R[RAM_ARTHUR + 3] = 4; R[RAM_ARTHUR + 4] = R[RAM_ARTHUR + 5] = 0; }
    }
    printf("  %s: clock after going past zero: %02x%02x\n", id, R[RAM_TIME], R[RAM_TIME + 1]);
    expect("puppets", R[RAM_TIME] == 0xFF);

    /* Big Men: the nine in the same life. Five, a life lost and the other four are not enough */
    for (int point = 0; point < 2; point++) {
        start(1);
        R[RAM_CHECKPT] = (uint8_t)point;
        kill_some(0x0A, 0, 5);
        run(200);
        blow();
        for (int i = 0; i < 2000 && in_level(); i++) frame(0, 0);
        if (!wait_level(3000)) { failed++; printf("  FAIL %s: no new life\n", id); }
        safe = 1; run(30);
        int left = kill_some(0x0A, 5, 9);
        if (left != 4) { failed++; printf("  FAIL %s: %d Big Men after a life lost\n", id, 5 + left); }
        expect("bigmen", 0);
    }
    /* Big Men: all but one, and then the last one */
    start(1);
    { int left = 0;
      for (int i = 0; i < 40; i++) if (R[RAM_ENEMIES + 48 * i] && R[RAM_ENEMIES + 48 * i + 21] == 0x0A) left = i;
      R[RAM_ENEMIES + 48 * left + 21] = 0; uint8_t in_use = R[RAM_ENEMIES + 48 * left]; R[RAM_ENEMIES + 48 * left] = 0;
      kill(0x0A); expect("bigmen", 0);
      R[RAM_ENEMIES + 48 * left] = in_use; R[RAM_ENEMIES + 48 * left + 21] = 0x0A; }
    kill(0x0A);
    expect("bigmen", 1);

    /* the whole first loop: coins, both bonuses, going back for the shield, the trap */
    start(0);
    int coins = 0;
    for (int l = 0; l < 6; l++) {
        coins += touch(2) + touch(3);
        touch(1);
        if (l == 0) expect("bothbonus", 0);
        if (l == 5) {
            R[RAM_WEAPON] = 1; R[RAM_PHASE] = 2; R[RAM_STEP] = 0; R[0x0E] = 0;
            run(400);
            expect("noshield", 1);
            wait_level(2000); run(30);
            if (R[RAM_LEVEL] != 4) { failed++; printf("  FAIL %s: not sent back\n", id); }
            open_door(0, 3, 60); wait_level(2000); run(30);
        } else expect("noshield", 0);
        open_door(0, 3, 60);
        if (!wait_level(3000) && l < 5) { failed++; printf("  FAIL %s: level %d does not start\n", id, l + 2); }
        run(30);
    }
    if (coins != 48) { failed++; printf("  FAIL %s: %d coins and bags\n", id, coins); }
    expect("bothbonus", 1); expect("rich", 1); expect("loop1", 0);
    for (int loop = 0; loop < 2; loop++) {
        if (R[RAM_LEVEL] != 6) { failed++; printf("  FAIL %s: not in the last level\n", id); }
        R[RAM_PHASE] = 2; R[RAM_STEP] = 0; R[0x0E] = 0;
        for (int i = 0; i < 6000 && R[RAM_LOOP] == loop; i++) frame(0, 0);
        printf("  %s: loop %d, music and intro flag %02x\n", id, R[RAM_LOOP], R[RAM_INTRO_DONE]);
        if (loop) break;
        expect("loop1", 1); expect("onecredit", 1); expect("loop2", 0);
        wait_level(3000);
        R[RAM_LEVEL] = 5; run(5); R[RAM_LEVEL] = 5;
        open_door(0, 3, 60); wait_level(3000); run(30);
    }
    expect("loop2", 1); expect("cheater", 0);

    /* game over and 14 continues */
    start(0);
    int cont = 0;
    for (int i = 0; i < 60000 && cont < 14; i++) {
        R[RAM_CREDITS] = 0; R[RAM_CREDITS + 1] = 20;
        if (in_level()) { R[RAM_LIVES] = 1; R[0x90] = 1; }
        int lives = R[RAM_LIVES], sub = R[RAM_SUB];
        int push = sub == 4 && i % 8 < 4;
        frame(push ? IN_FIRE : 0, push ? SYS_START1 : 0);      /* fire + start */
        if (sub == 4 && !lives && R[RAM_LIVES]) { cont++; if (cont == 13) expect("spender", 0); }
    }
    if (cont != 14) { failed++; printf("  FAIL %s: %d continues\n", id, cont); }
    expect("spender", 1);

    /* scores: with the initials written in the game. In easy or with cheats, no */
    for (int k = 0; k < 3; k++) {
        remove(path);
        ach_init(dir, 0);
        start(0);
        if (k == 1) { board.dsw2 = 0xDB; run(5); board.dsw2 = 0xFB; }
        if (k == 2) { dbg.freeze_time = 1; run(2); dbg.freeze_time = 0; }
        R[RAM_SCORE] = 0; R[RAM_SCORE + 1] = 0x12; R[RAM_SCORE + 2] = 0x34; R[RAM_SCORE + 3] = 0;
        R[RAM_LIVES] = 1; R[0x90] = 1;
        for (int i = 0; i < 9000 && R[RAM_SUB] != 4; i++) frame(R[RAM_SUB] == 3 && i % 20 < 4 ? IN_FIRE : 0, 0);
        run(5);
        expect("score", k ? 0 : 1);
        if (!k) {
            char l[200]; FILE *f = fopen(path, "r");
            while (f && fgets(l, sizeof l, f)) if (l[0] == 'S') printf("  %s", l);
            if (f) fclose(f);
        }
    }

    /* in the forest of level 1, dying: Arthur is put where the blow would throw him */
    start(0);
    R[RAM_NAKED] = 1; blow(); run(2);
    for (int i = 0; i < 60 && has("toolate") != 1; i++) {
        for (int k = 0; k < 30; k++) {
            uint8_t *o = object(k);
            if (!o[0] || o[21] || o[2] || (o[6] << 8 | o[7]) != 2416 || o[3] > 1) continue;
            o[1] = 1; o[3] = 1; o[4] = 2;
            R[0xA0] = o[6]; R[0xA1] = o[7]; R[0xA2] = o[9]; R[0xA3] = o[10];
            memcpy(R + RAM_ARTHUR + 6, o + 6, 2); memcpy(R + RAM_ARTHUR + 9, o + 9, 2);
        }
        frame(0, 0);
    }
    expect("toolate", 1);

    /* with cheats it is marked, also after turning them off; without them, the mark goes */
    remove(path);
    ach_init(dir, 0);
    start(0);
    dbg.god = 1; run(2); dbg.god = 0;
    kill(0x05); open_door(0, 1, 60);
    expect("arremer", 3); expect("superboy", 3); expect("level1", 0);
    ach_init(dir, 0);                           /* read again */

    /* recording a game counts; watching it, or taking it over, does not */
    char rec[320];
    snprintf(rec, sizeof rec, "%s/test.gnginp", dir);
    start(0);
    if (rec_start(rec, "")) { failed++; printf("  FAIL: cannot record\n"); }
    for (int i = 0; i < 100; i++) { rec_frame(); frame(0, 0); }
    kill(0x05);
    rec_stop();
    expect("arremer", 1);
    remove(path);
    ach_init(dir, 0);
    if (play_start(rec)) { failed++; printf("  FAIL: cannot play\n"); }
    for (int i = 0; i < 50; i++) { rec_frame(); frame(0, 0); }
    kill(0x05);
    expect("arremer", 0);
    dbg.god = 0;
    play_stop();                                /* F10: the player goes on */
    touch(1); open_door(0, 0, 60);
    expect("bonus", 0); expect("superboy", 0); expect("firemaster", 0);

    /* the other way round: cheats do not spoil a clean one */
    start(0);
    kill(0x05);
    expect("arremer", 1);
    start(0);
    dbg.god = 1; run(2); dbg.god = 0;
    kill(0x05);
    expect("arremer", 1);
    remove(path);
    ach_init(dir, 0);

    /* the fast processor counts, with its mark; and it is read again */
    start(0);
    fast = 1;
    cpu_cycles_frame = 2 * CYCLES_PER_FRAME;
    kill(0x05); open_door(0, 1, 60);
    fast = 0;
    cpu_cycles_frame = CYCLES_PER_FRAME;
    ach_init(dir, 0);
    start(0);
    kill(0x05);
    expect("arremer", 2); expect("superboy", 2); expect("level1", 2);
    /* both loops cheating */
    start(6);
    dbg.god = 1; run(2); dbg.god = 0;
    R[RAM_LOOP] = 1; run(2);
    R[RAM_PHASE] = 2; R[RAM_STEP] = 0; R[0x0E] = 0;
    for (int i = 0; i < 6000 && R[RAM_LOOP] == 1; i++) frame(0, 0);
    expect("cheater", 1); expect("loop2", 3);
    printf("  %s: %s\n", id, failed == before ? "ok" : "FAILED");
}

int main(int argc, char **argv) {
    snprintf(dir, sizeof dir, "%s", argc > 1 ? argv[1] : ".");
    snprintf(path, sizeof path, "%s/logros.txt", dir);
    versions_init();
    if (getenv("GNG_WIDE")) wide_objects = 1;      /* 16:9 with the PLAYABLE margins */
    if (argc > 3 && !strcmp(argv[3], "only-start")) {       /* what is told to the launcher on starting */
        version_select(argv[2]);
        ach_init(dir, 0);
        run(10);
        ach_end();
        return 0;
    }
    for (int i = 0; i < gng_nversions; i++) {
        const char *id = gng_versions[i].id;
        if (argc > 2 && strcmp(argv[2], id)) continue;
        if (gng_versions[i].hw != HW_GNG || !strcmp(id, "gngprot")) continue;
        test(id);
    }
    ach_end();
    printf("%s\n", failed ? "FAILED" : "All ok");
    return failed != 0;
}
