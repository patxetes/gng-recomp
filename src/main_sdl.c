/*
 * main_sdl.c - Ghosts'n Goblins recompilado, con ventana (SDL2).
 *
 *   ./build/gng            (desde la raíz del proyecto, tras 'make')
 *
 * Controles (los mismos que MAME por defecto):
 *   5 / 6           moneda jugador 1 / 2
 *   1 / 2           empezar 1 / 2 jugadores
 *   flechas         mover (arriba/abajo: escaleras y agacharse)
 *   Ctrl izq. o Z   disparar
 *   Alt izq. o X    saltar
 *   Tab             menú de configuración (DIP switches, volumen, vídeo)
 *   Solo con el modo depuración activado (Tab > Partida > Depuración):
 *   F1              panel de depuración (nivel, vidas, tiempo...)
 *   L / T           trucos: vidas infinitas / tiempo congelado
 *   W               cambiar de arma en plena partida
 *   G               modo dios (enemigos y disparos no hacen daño)
 *   + / -           nivel en el que empezará la próxima partida
 *   F5 / F7         guardar / cargar estado (out/estado_<versión>.sav)
 *   Siempre:
 *   P               pausa
 *   M               silenciar / activar el sonido
 *   F2              aspecto: 4:3 de monitor arcade / píxeles cuadrados
 *   F3              reiniciar la placa
 *   F11, Alt+Intro  pantalla completa
 *   Esc             salir
 *
 * Mando (SDL GameController, p. ej. Xbox/PlayStation):
 *   cruceta o stick izq. = mover, A = saltar, X o B = disparar,
 *   Start = empezar, Select/Back = moneda, botón central = menú.
 *   En el menú: cruceta, A = cambiar, B = volver.
 *
 * La configuración se guarda en ~/.config/gng-recomp/gng.cfg
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL.h>

#include "cpu.h"
#include "runtime.h"
#include "video.h"
#include "sound.h"
#include "debug.h"
#include "config.h"
#include "menu.h"
#include "version.h"
#ifdef GNG_ENGINE
#include "engine/setup.h"
#endif
#include "transfer.h"
#include "gamevars.h"
#include "lang.h"
#include "port_version.h"
#include "input.h"
#include "scores.h"
#include "achievements.h"
#include "ach_launcher.h"
#include "loading.h"
#include "crt.h"
#include "replay.h"
#include "png.h"
#include "export.h"
#include "platform.h"
#include <time.h>
#include <sys/stat.h>
#include <ctype.h>

#define FRAME_HZ 59.637

static uint32_t fb[SCREEN_W * SCREEN_H], fb_clean[SCREEN_W * SCREEN_H];
static uint32_t fb_wide[WIDE_W * SCREEN_H];     /* 16:9: márgenes + el centro */
static SDL_Window *win;
static SDL_Renderer *renderer;      /* para cambiar el VSync desde el menú */
static SDL_AudioDeviceID audio;

/* VSync: la imagen se presenta al ritmo del monitor y el juego
   corre al de su sonido. En cada refresco se emula 0, 1 o 2 frames según lo
   que quede en la cola de audio, así que con un monitor de 60 Hz (la placa va
   a 59,637) de vez en cuando se repite un frame, y con uno de 120/144 Hz cada
   frame se presenta varias veces. Sin sonido se cuenta por tiempo. */
static void apply_vsync(void) {
#if SDL_VERSION_ATLEAST(2, 0, 18)
    if (renderer) SDL_RenderSetVSync(renderer, cfg.vsync);
#endif
}

static int vsync_frames_due(double frame_ticks, Uint64 freq) {
    static double last, acc;
    double now = (double)SDL_GetPerformanceCounter();
    if (last == 0) last = now;
    acc += now - last;
    last = now;
    if (acc > frame_ticks * 3) acc = frame_ticks * 3;
    if (audio) {
        acc = 0;
        double ms = SDL_GetQueuedAudioSize(audio) * 1000.0 / (SOUND_RATE * 2 * sizeof(int16_t));
        (void)freq;
        return ms < 25 ? 2 : ms < 50 ? 1 : 0;
    }
    int n = (int)(acc / frame_ticks);
    if (n > 2) n = 2;
    acc -= n * frame_ticks;
    return n;
}
static int running = 1;

/* Reiniciar la placa (o cargar un estado) deja los DIP de MAME: poner los nuestros */
static void apply_dips(void) {
    if (version_cur()->hw == HW_DIAMRUN) {
        board.dsw1 = cfg.dr_dsw1;
        board.dsw2 = cfg.dr_dsw2;
        return;
    }
    board.dsw1 = cfg.dsw1;
    board.dsw2 = cfg.dsw2;
}

/* ---- capturas y grabaciones ---- */

/* carpeta/<prefijo>_AAAAMMDD_HHMMSS.<ext> (con _2, _3... si ya existe) */
static const char *dated_path(const char *sub, const char *prefix, const char *ext) {
    static char p[700], dir[600];
    snprintf(dir, sizeof dir, "%s%c%s", config_dir(), PLAT_SEP, sub);
    if (!plat_is_dir(dir)) plat_mkdir(dir);
    time_t t = time(NULL);
    struct tm *tm = localtime(&t);
    char stamp[32];
    strftime(stamp, sizeof stamp, "%Y%m%d_%H%M%S", tm);
    snprintf(p, sizeof p, "%s%c%s_%s.%s", dir, PLAT_SEP, prefix, stamp, ext);
    for (int k = 2; plat_file_exists(p) && k < 100; k++)
        snprintf(p, sizeof p, "%s%c%s_%s_%d.%s", dir, PLAT_SEP, prefix, stamp, k, ext);
    return p;
}

static int shot_req;            /* F12: captura al terminar este frame (2: con el menú, tal cual se ve) */

static void save_shot(const uint32_t *px, int w) {
    const char *p = dated_path("capturas", version_cur()->id, "png");
    debug_message(tr(png_save(p, px, w, SCREEN_H) ? TXT_MSG_SHOT_FAIL : TXT_MSG_SHOT));
    if (!plat_file_exists(p)) return;
    printf("%s\n", p);
}

static int scores_blocked;      /* la partida viene de una grabación: no cuenta */

static void rec_toggle(void) {
    char m[128];
    if (rec_mode == REC_RECORDING) {
        unsigned s = (unsigned)(rec_frames() / 59.637);
        rec_stop();
        snprintf(m, sizeof m, tr(TXT_MSG_REC_SAVED), s / 60, s % 60);
        debug_message(m);
        return;
    }
    if (rec_mode == REC_PLAYING) play_stop();
    const char *p = dated_path("grabaciones", version_cur()->id, "gnginp");
    /* ficha: fecha y filtros de ahora (para exportar «como se jugó") */
    char meta[400], fecha[32];
    time_t t = time(NULL);
    strftime(fecha, sizeof fecha, "%Y-%m-%d %H:%M", localtime(&t));
    snprintf(meta, sizeof meta,
             "fecha=%s\nformato=%s\nmargenes_placa=%d\naspecto=%s\nscanlines=%d\ncrt=%d\ncurvatura=%d\n",
             fecha, cfg.wide ? "16:9" : "4:3", cfg.wide_original, cfg.aspect43 ? "4:3" : "cuadrado",
             cfg.scanlines, cfg.crt, cfg.crt_curve);
    if (rec_start(p, meta)) { debug_message(tr(TXT_MSG_REC_FAIL)); return; }
    debug_message(tr(TXT_MSG_REC_ON));
    printf("%s\n", p);
}

/* Lo que rompe la grabación (reiniciar, cargar estado, cambiar de versión)
   la termina; también la reproducción */
static void rec_interrupt(void) {
    if (rec_mode == REC_RECORDING) { rec_stop(); debug_message(tr(TXT_MSG_REC_CUT)); }
    else if (rec_mode == REC_PLAYING) { play_stop(); debug_message(tr(TXT_MSG_PLAY_STOP)); }
}

/* ---- reproductor de grabaciones ----
   ◄ ►: velocidad (REW x8 ... x8); en pausa (P), fotograma a fotograma.
   ▲ ▼: 10 s adelante / atrás. G: ir a un frame o a un tiempo (m:ss).
   Fuera de x1 no suena. */
static const float play_speeds[] = { -8, -4, -2, -1, 0.5f, 1, 1.5f, 2, 4, 8 };
#define PLAY_X1 5
static int play_speed = PLAY_X1;
static double play_acc;                 /* frames pendientes (fracciones) */
static Uint64 play_last;                /* para medir el tiempo fuera de x1 */
static int goto_on;                     /* escribiendo a dónde ir */
static char goto_buf[12];

static void player_reset(void) { play_speed = PLAY_X1; play_acc = 0; goto_on = 0; }

static void player_show(void) {         /* la imagen del punto al que se ha ido */
    video_render(fb_clean);
    if (audio) SDL_ClearQueuedAudio(audio);
}

static void player_seek(long target) {
    if (target < 0) target = 0;
    play_seek((unsigned)target);
    if (rec_mode == REC_PLAYING) player_show();
}

static void player_speed(int d) {
    int n = (int)(sizeof play_speeds / sizeof play_speeds[0]);
    play_speed += d;
    if (play_speed < 0) play_speed = 0;
    if (play_speed >= n) play_speed = n - 1;
    play_acc = 0;
    play_last = 0;
    if (audio) SDL_ClearQueuedAudio(audio);
}

/* Fuera de x1: avanzar o retroceder lo que toque por el tiempo pasado */
static void player_run(int *paused) {
    Uint64 now = SDL_GetPerformanceCounter();
    double dt = play_last ? (double)(now - play_last) / (double)SDL_GetPerformanceFrequency() : 0;
    play_last = now;
    if (dt > 0.1) dt = 0.1;
    play_acc += play_speeds[play_speed] * dt * 59.637;
    long f = (long)rec_frames(), total = (long)play_total();
    if (play_acc >= 1) {
        long n = (long)play_acc;
        play_acc -= n;
        if (f + n >= total - 1) { player_reset(); n = total - 1 - f; }   /* el final, a x1 */
        if (n > 0) player_seek(f + n);
    } else if (play_acc <= -1) {
        long n = (long)-play_acc;
        play_acc += n;
        if (f - n <= 0) { n = f; player_reset(); *paused = 1; }        /* principio: en pausa */
        player_seek(f - n);
    }
}

/* frame (F 1234) o tiempo (1:23) */
static void goto_apply(void) {
    char *c = strchr(goto_buf, ':');
    long f = c ? (long)((atol(goto_buf) * 60 + atol(c + 1)) * 59.637) : atol(goto_buf);
    goto_on = 0;
    if (goto_buf[0]) player_seek(f);
}

/* 1 si la tecla o el botón era para el reproductor */
static int player_event(const SDL_Event *e, int *paused) {
    int key = -1;
    if (e->type == SDL_KEYDOWN) {
        SDL_Scancode sc = e->key.keysym.scancode;
        if (goto_on) {
            size_t n = strlen(goto_buf);
            SDL_Keycode sym = e->key.keysym.sym;
            if (sc == SDL_SCANCODE_RETURN || sc == SDL_SCANCODE_KP_ENTER) goto_apply();
            else if (sc == SDL_SCANCODE_ESCAPE) goto_on = 0;
            else if (sc == SDL_SCANCODE_BACKSPACE) { if (n) goto_buf[n - 1] = 0; }
            else if (n + 1 < sizeof goto_buf &&
                     ((sym >= SDLK_0 && sym <= SDLK_9) || (sym >= SDLK_KP_1 && sym <= SDLK_KP_0) ||
                      ((sym == SDLK_COLON || sym == SDLK_PERIOD || sym == SDLK_KP_PERIOD) && !strchr(goto_buf, ':')))) {
                char ch = sym >= SDLK_0 && sym <= SDLK_9 ? (char)sym :
                          sym == SDLK_KP_0 ? '0' : sym >= SDLK_KP_1 && sym <= SDLK_KP_9 ? (char)('1' + sym - SDLK_KP_1) : ':';
                goto_buf[n] = ch; goto_buf[n + 1] = 0;
            }
            return 1;
        }
        if (sc == SDL_SCANCODE_G) { goto_on = 1; goto_buf[0] = 0; return 1; }
        if (sc == SDL_SCANCODE_LEFT) key = 0;
        else if (sc == SDL_SCANCODE_RIGHT) key = 1;
        else if (sc == SDL_SCANCODE_UP) key = 2;
        else if (sc == SDL_SCANCODE_DOWN) key = 3;
    } else if (e->type == SDL_CONTROLLERBUTTONDOWN) {
        int b = e->cbutton.button;
        if (b == SDL_CONTROLLER_BUTTON_DPAD_LEFT) key = 0;
        else if (b == SDL_CONTROLLER_BUTTON_DPAD_RIGHT) key = 1;
        else if (b == SDL_CONTROLLER_BUTTON_DPAD_UP) key = 2;
        else if (b == SDL_CONTROLLER_BUTTON_DPAD_DOWN) key = 3;
        else if (b == SDL_CONTROLLER_BUTTON_X) { *paused = !*paused; return 1; }   /* pausa con el mando */
    }
    if (key < 0) return 0;
    long f = (long)rec_frames();
    if (key >= 2) player_seek(f + (key == 2 ? 600 : -600));     /* 10 s */
    else if (*paused) {                                          /* fotograma a fotograma */
        if (key == 1) player_seek(f + 1);
        else player_seek(f - 1);
    }
    else player_speed(key ? 1 : -1);
    return 1;
}

/* Segunda línea del indicador PLAY */
static const char *player_status(int paused) {
    static char s[48];
    float sp = play_speeds[play_speed];
    if (goto_on) snprintf(s, sizeof s, tr(TXT_TAG_GOTO), goto_buf);
    else if (paused) snprintf(s, sizeof s, "%s", tr(TXT_TAG_PAUSE));
    else if (sp < 0) snprintf(s, sizeof s, "REW x%g", -sp);
    else if (sp > 1) snprintf(s, sizeof s, "FFWD x%g", sp);
    else snprintf(s, sizeof s, "x%g", sp);
    return s;
}

static void load_version(int idx);
static int version_by_id(const char *id);

static void play_file(const char *path) {
    char id[16], m[128];
    if (rec_mode != REC_IDLE) rec_interrupt();
    if (rec_peek_version(path, id, sizeof id)) { debug_message(tr(TXT_MSG_REC_BAD)); return; }
    if (strcmp(id, version_cur()->id)) {
        int idx = -1;
        for (int i = 0; i < gng_nversions; i++) if (!strcmp(gng_versions[i].id, id)) idx = i;
        if (idx < 0) {          /* esa versión no está compilada */
            snprintf(m, sizeof m, tr(TXT_MSG_REC_NO_VERSION), id);
            debug_message(m);
            return;
        }
        transfer_cancel();
        load_version(idx);
    }
    scores_abort();
    int r = play_start(path);
    if (r) { debug_message(tr(r == -2 ? TXT_MSG_REC_OLD : TXT_MSG_REC_BAD)); return; }
    scores_blocked = 1;
    player_reset();
    debug_message(tr(TXT_MSG_PLAY_ON));
}

/* Las grabaciones de la carpeta, de la más nueva a la más vieja (el nombre
   es versión_AAAAMMDD_HHMMSS[_n].gnginp) */
typedef struct { char name[128], label[16], info[48]; } rec_entry_t;
static rec_entry_t recs[200];
static int nrecs;

static const char *rec_dir(void) {
    static char d[600];
    snprintf(d, sizeof d, "%s%cgrabaciones", config_dir(), PLAT_SEP);
    return d;
}

static void rec_add(const char *name, void *ctx) {
    (void)ctx;
    size_t n = strlen(name);
    const char *u = strchr(name, '_');
    if (n < 8 || n >= sizeof recs[0].name || strcmp(name + n - 7, ".gnginp") || !u || strlen(u) < 16 ||
        nrecs >= (int)(sizeof recs / sizeof recs[0]))
        return;
    rec_entry_t *r = &recs[nrecs++];
    snprintf(r->name, sizeof r->name, "%s", name);
    /* 08-12 20:25 */
    snprintf(r->label, sizeof r->label, "%.2s-%.2s %.2s:%.2s", u + 7, u + 5, u + 10, u + 12);
    char path[800], id[16] = "";
    unsigned frames = 0;
    snprintf(path, sizeof path, "%s%c%s", rec_dir(), PLAT_SEP, name);
    FILE *f = fopen(path, "rb");
    if (f) {
        unsigned char h[52];
        if (fread(h, 1, sizeof h, f) == sizeof h) {
            snprintf(id, sizeof id, "%.15s", (char *)h + 32);
            frames = h[48] | h[49] << 8 | h[50] << 16 | (unsigned)h[51] << 24;
        }
        fclose(f);
    }
    for (char *q = id; *q; q++) *q = (char)toupper((unsigned char)*q);
    unsigned s = (unsigned)(frames / 59.637);
    snprintf(r->info, sizeof r->info, "%s  %u:%02u", id, s / 60, s % 60);
    /* de la ficha: nivel máximo y T (trucos) / R (procesador rápido) */
    char meta[600], v[64];
    if (!rec_read_meta(path, meta, sizeof meta) && meta[0]) {
        size_t l = strlen(r->info);
        if (!meta_get(meta, "nivel_max", v, sizeof v)) l += (size_t)snprintf(r->info + l, sizeof r->info - l, "  N%s", v);
        if (!meta_get(meta, "trucos", v, sizeof v) && strcmp(v, "no") && l < sizeof r->info)
            l += (size_t)snprintf(r->info + l, sizeof r->info - l, " T");
        if (!meta_get(meta, "procesador_rapido", v, sizeof v) && atoi(v) && l < sizeof r->info)
            snprintf(r->info + l, sizeof r->info - l, " R");
    }
}

static int rec_cmp(const void *a, const void *b) {     /* por fecha, la más nueva antes */
    return strcmp(strchr(((const rec_entry_t *)b)->name, '_'), strchr(((const rec_entry_t *)a)->name, '_'));
}

static void rec_list_refresh(void) {
    nrecs = 0;
    if (plat_is_dir(rec_dir())) plat_list_dir(rec_dir(), rec_add, NULL);
    qsort(recs, (size_t)nrecs, sizeof recs[0], rec_cmp);
}
static int rec_count(void) { return nrecs; }
static const char *rec_label(int i) { return i < nrecs ? recs[i].label : ""; }
static const char *rec_info(int i) { return i < nrecs ? recs[i].info : ""; }

static void play_index(int i) {
    char p[900];
    if (i >= nrecs) { debug_message(tr(TXT_MSG_REC_NONE)); return; }
    snprintf(p, sizeof p, "%s%c%s", rec_dir(), PLAT_SEP, recs[i].name);
    play_file(p);
}

static void play_toggle(void) {         /* F10: la más nueva */
    if (rec_mode == REC_PLAYING) { play_stop(); debug_message(tr(TXT_MSG_PLAY_STOP)); return; }
    rec_list_refresh();
    play_index(0);
}

static void open_menu(void) { rec_list_refresh(); menu_open(); }

/* ---- exportar a vídeo ----
   La placa se guarda antes y se recupera después (la exportación la deja al
   final de la grabación). Si la grabación es de otra versión, se carga esa y
   al terminar se vuelve a la de antes (empezando de nuevo). */
static int exporting, export_prev_version;
static uint8_t *export_saved;
static debug_t export_dbg;      /* los trucos de la partida: la grabación pone los suyos */

static export_look_t current_look(void) {
    export_look_t l = { cfg.wide, cfg.wide_original, cfg.aspect43, cfg.scanlines, cfg.crt, cfg.crt_curve };
    return l;
}

static void export_index(int i) {
    char p[900], id[16], out[900];
    if (i >= nrecs) { debug_message(tr(TXT_MSG_REC_NONE)); return; }
    if (rec_mode != REC_IDLE) rec_interrupt();
    snprintf(p, sizeof p, "%s%c%s", rec_dir(), PLAT_SEP, recs[i].name);
    if (rec_peek_version(p, id, sizeof id)) { debug_message(tr(TXT_MSG_REC_BAD)); return; }
    int idx = -1;
    for (int k = 0; k < gng_nversions; k++) if (!strcmp(gng_versions[k].id, id)) idx = k;
    if (idx < 0) { char m[96]; snprintf(m, sizeof m, tr(TXT_MSG_REC_NO_VERSION), id); debug_message(m); return; }
    export_prev_version = version_index();
    export_dbg = dbg;
    free(export_saved);
    export_saved = NULL;
    if (idx == export_prev_version) {           /* para volver a esta partida */
        export_saved = malloc(rec_state_size());
        if (export_saved) rec_state_save(export_saved);
    } else {
        transfer_cancel();
        load_version(idx);
    }
    scores_abort();
    char dir[700];
    snprintf(dir, sizeof dir, "%s%cvideos", config_dir(), PLAT_SEP);
    if (!plat_is_dir(dir)) plat_mkdir(dir);
    snprintf(out, sizeof out, "%s%c%.*s.mp4", dir, PLAT_SEP, (int)(strlen(recs[i].name) - 7), recs[i].name);
    export_look_t l = current_look();
    if (export_start(p, out, cfg.export_filters, &l)) {
        printf("%s: %s\n", tr(TXT_MSG_EXPORT_FAIL), export_error());
        debug_message(tr(TXT_MSG_EXPORT_FAIL));
        return;
    }
    exporting = 1;
    if (audio) SDL_ClearQueuedAudio(audio);
}

static void export_end(int result) {     /* 0 bien, -1 error, 1 cancelada */
    exporting = 0;
    dbg = export_dbg;
    if (export_saved && version_index() == export_prev_version) {
        rec_state_load(export_saved, rec_state_size());
    } else if (version_index() != export_prev_version) load_version(export_prev_version);
    free(export_saved);
    export_saved = NULL;
    scores_blocked = 1;         /* la partida en curso, si la había, ya no puntúa limpia */
    if (result == 0) {
        printf("%s\n", export_output());
        debug_message(tr(export_used_ffmpeg() ? TXT_MSG_EXPORT_DONE : TXT_MSG_EXPORT_PNG));
    } else if (result < 0) {
        printf("%s: %s\n", tr(TXT_MSG_EXPORT_FAIL), export_error());
        debug_message(tr(TXT_MSG_EXPORT_FAIL));
    } else debug_message(tr(TXT_MSG_EXPORT_CANCEL));
}

/* Un trozo de exportación (~40 ms, para que la ventana siga viva) */
static void export_tick(void) {
    Uint32 t0 = SDL_GetTicks();
    int r = 1;
    while (r > 0 && SDL_GetTicks() - t0 < 40) r = export_step();
    if (r <= 0) export_end(r);
}

static void draw_export(uint32_t *fb) {
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) fb[i] = (fb[i] >> 3) & 0x1F1F1F;
    const char *a = tr(TXT_EXPORT_TITLE), *b = tr(TXT_EXPORT_KEYS);
    char pc[16];
    int p = export_progress();
    snprintf(pc, sizeof pc, "%d%%", p / 10);
    video_text(fb, (32 - video_text_len(a)) / 2, 10, a, 0xF0F0F0);
    video_text(fb, (32 - video_text_len(pc)) / 2, 13, pc, 0xF0C020);
    for (int y = 13 * 8 + 14; y < 13 * 8 + 20; y++)       /* barra */
        for (int x = 32; x < 224; x++)
            fb[y * SCREEN_W + x] = (x - 32) * 1000 < p * 192 ? 0xF0C020 : 0x403020;
    video_text(fb, (32 - video_text_len(b)) / 2, 17, b, 0x909090);
}

/* gng --exportar GRABACIÓN [SALIDA.mp4] [--sin-filtros], sin ventana */
static int export_cli(int argc, char **argv) {
    const char *rec = argv[2], *out = NULL;
    int filters = cfg.export_filters;
    for (int i = 3; i < argc; i++) {
        if (!strcmp(argv[i], "--sin-filtros")) filters = 0;
        else out = argv[i];
    }
    char id[16], def[900];
    if (rec_peek_version(rec, id, sizeof id) || version_select(id) < 0) {
        fprintf(stderr, "%s: %s\n", tr(TXT_MSG_REC_BAD), rec);
        return 1;
    }
    if (!out) {                 /* junto a la grabación, con .mp4 */
        snprintf(def, sizeof def, "%s", rec);
        char *d = strrchr(def, '.');
        if (d) *d = 0;
        strncat(def, ".mp4", sizeof def - strlen(def) - 1);
        out = def;
    }
    export_look_t l = current_look();
    if (!export_have_ffmpeg()) fprintf(stderr, "%s\n", tr(TXT_MSG_EXPORT_PNG));
    if (export_start(rec, out, filters, &l)) { fprintf(stderr, "%s: %s\n", tr(TXT_MSG_EXPORT_FAIL), export_error()); return 1; }
    int r, last = -1;
    while ((r = export_step()) > 0)
        if (export_progress() / 10 != last) { last = export_progress() / 10; fprintf(stderr, "\r%3d%%", last); fflush(stderr); }
    fputc('\n', stderr);
    if (r < 0) { fprintf(stderr, "%s: %s\n", tr(TXT_MSG_EXPORT_FAIL), export_error()); return 1; }
    printf("%s\n", export_output());
    return 0;
}


static void reset_board(void) {
    rec_interrupt();
    scores_abort();
    version_reset();
    apply_dips();
}

/* Fichero de estado (F5/F7): uno por versión */
/* Estado guardado de una ranura: la 0 es el fichero de siempre */
static const char *slot_path(int slot) {
    static char p[600];
    if (slot) snprintf(p, sizeof p, "%s/estado_%s_%d.sav", config_dir(), version_cur()->id, slot);
    else snprintf(p, sizeof p, "%s/estado_%s.sav", config_dir(), version_cur()->id);
    return p;
}
static const char *state_path(void) { return slot_path(cfg.state_slot); }

/* Valor de RANURA en DEPURACIÓN ("3 VACÍA" / "3 08-12") y su ayuda */
static const char *slot_text(int help) {
    static char s[96];
    struct stat st;
    if (stat(state_path(), &st)) {
        if (help) return tr(TXT_H_DBG_SLOT_EMPTY);
        snprintf(s, sizeof s, "%d %s", cfg.state_slot, tr(TXT_SLOT_EMPTY));
        return s;
    }
    struct tm *tm = localtime(&st.st_mtime);
    char d[32];
    if (help) {
        strftime(d, sizeof d, "%d-%m %H:%M", tm);
        snprintf(s, sizeof s, tr(TXT_H_DBG_SLOT), d);
    } else {
        strftime(d, sizeof d, "%d-%m", tm);
        snprintf(s, sizeof s, "%d %s", cfg.state_slot, d);
    }
    return s;
}

static void slot_change(int dir) {
    char m[96];
    cfg.state_slot = (cfg.state_slot + dir + 10) % 10;
    snprintf(m, sizeof m, tr(TXT_MSG_SLOT), slot_text(0));
    debug_message(m);
}

static void set_title(void) {
    char t[160];
    snprintf(t, sizeof t, "%s - %s", tr(TXT_WINDOW_TITLE), version_cur()->id);
    SDL_SetWindowTitle(win, t);
}

/* Sin modo depuración: como la máquina original, sin trucos ni panel */
static void debug_off(void) {
    dbg.panel = dbg.inf_lives = dbg.freeze_time = dbg.god = dbg.free_cam = 0;
    dbg.start_level = 0;
    dbg.weapon_req = -1;
}

static void set_cpu_speed(void) {
    cpu_cycles_frame = cfg.fast_cpu ? 2 * CYCLES_PER_FRAME : CYCLES_PER_FRAME;
}

/* Después de cargar otra versión (desde el menú o al seguir la partida en ella) */
static void version_loaded(void) {
    apply_dips();
    set_title();
    snprintf(cfg.version, sizeof cfg.version, "%s", version_cur()->id);
}

static void load_version(int idx) {
    if (rec_mode == REC_RECORDING) rec_interrupt();     /* (al reproducir, la carga ella misma) */
    scores_abort();
    if (version_select(gng_versions[idx].id) < 0) { running = 0; return; }
    version_loaded();
}

static int version_by_id(const char *id) {
    for (int i = 0; i < gng_nversions; i++)
        if (!strcmp(gng_versions[i].id, id)) return i;
    return 0;
}

/* Pantalla de carga: src/loading.c */
#define BOOT_FRAMES 340         /* lo que dura el test de arranque (gngb) */
/* Solo en el primer arranque: aviso de que se ha compilado con Diamond Run */
static int boot_notice = -1;
static void draw_loading(uint32_t *out, const char *line, int progress) {
    loading_draw(out, line, progress, SDL_GetTicks(), cfg.wide);
    if (boot_notice < 0) {
        boot_notice = 0;
        for (int i = 0; i < gng_nversions; i++)
            if (gng_versions[i].hw == HW_DIAMRUN) boot_notice = 1;
    }
    if (boot_notice == 1) {
        const char *m = tr(TXT_LOADING_DR);
        video_text(out, (32 - video_text_len(m)) / 2, 19, m, 0x40E0F0);
    }
}

static int frame_is_black(const uint32_t *f) {
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) if (f[i]) return 0;
    return 1;
}

/* Sonido del frame a la cola de SDL (con volumen y silencio) */
static void queue_audio(void) {
    static int16_t snd[2 * 2048];       /* estéreo intercalado */
    int n = sound_fetch(snd, 2048);
    if (!audio) return;
    if (cfg.mute) memset(snd, 0, (size_t)n * 2 * sizeof(int16_t));
    else if (cfg.volume < 100)
        for (int i = 0; i < 2 * n; i++) snd[i] = (int16_t)(snd[i] * cfg.volume / 100);
    /* No dejar que la cola pase de ~100 ms (evita retraso acumulado) */
    if (SDL_GetQueuedAudioSize(audio) < SOUND_RATE / 10 * 2 * sizeof(int16_t))
        SDL_QueueAudio(audio, snd, (Uint32)(n * 2 * sizeof(int16_t)));
}

/* Menu > ABOUT. With no browser (consoles) at least the address can be read */
static void open_website(void) {
#if SDL_VERSION_ATLEAST(2, 0, 14)
    if (!SDL_OpenURL(PORT_URL)) return;
#endif
    char m[96];
    snprintf(m, sizeof m, tr(TXT_MSG_ABOUT_LINK), PORT_URL_TEXT);
    debug_message(m);
}

/* Lo que hay que hacer tras una tecla del menú */
static void menu_result(int r) {
    apply_dips();       /* los DIP valen al momento */
    if (r & MENU_CPU) set_cpu_speed();
    if (r & MENU_SOUND) sound_set_output(cfg.stereo, cfg.hq_sound);
    if (r & MENU_LANGUAGE) set_title();
    if (r & MENU_VERSION) {
        int target = version_by_id(cfg.version);
        if (target == version_index()) {
            transfer_cancel();
            debug_message(tr(TXT_MSG_SWITCH_CANCELLED));
        } else if (transfer_request(target)) {
            debug_message(tr(TXT_MSG_SWITCH_PENDING));
        } else load_version(target);
    } else if (r & MENU_RESET) {
        /* con un cambio pendiente, reiniciar arranca ya la versión elegida */
        int p = transfer_pending();
        transfer_cancel();
        if (p >= 0) load_version(p);
        else reset_board();
    }
    if (r & MENU_CTRL_DEFAULT) input_reset_player(menu_ctrl_player());
    if (r & MENU_PADDBG_DEFAULT) input_paddbg_defaults();
    if (r & MENU_CONTROLS) { input_save(); input_paddbg_save(); }
    if ((r & MENU_DEBUG) && !cfg.debug) debug_off();
    if (r & MENU_VIDEO)
        SDL_SetWindowFullscreen(win, cfg.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
    if (r & MENU_VSYNC) apply_vsync();
    if (r & MENU_LINK) open_website();
    if (r & MENU_REC) rec_toggle();
    if (r & MENU_EXPORT) export_index(menu_rec_selected());
    if (r & MENU_PLAY) {                /* la elegida en SISTEMA > VER GRABACIÓN (o parar) */
        if (rec_mode == REC_PLAYING) play_toggle();
        else play_index(menu_rec_selected());
    }
    if (r & MENU_CLOSED) config_save();
    if (r & MENU_QUIT) running = 0;
}

static int menu_key_from_event(const SDL_Event *e) {
    if (e->type == SDL_KEYDOWN) {
        switch (e->key.keysym.scancode) {
        case SDL_SCANCODE_UP: return MK_UP;
        case SDL_SCANCODE_DOWN: return MK_DOWN;
        case SDL_SCANCODE_LEFT: return MK_LEFT;
        case SDL_SCANCODE_RIGHT: return MK_RIGHT;
        case SDL_SCANCODE_RETURN: case SDL_SCANCODE_KP_ENTER:
        case SDL_SCANCODE_SPACE: return MK_OK;
        case SDL_SCANCODE_ESCAPE: case SDL_SCANCODE_BACKSPACE: return MK_BACK;
        case SDL_SCANCODE_TAB: return MK_CLOSE;
        case SDL_SCANCODE_R: return MK_FACTORY;
        default: return -1;
        }
    }
    switch (e->cbutton.button) {
    case SDL_CONTROLLER_BUTTON_DPAD_UP: return MK_UP;
    case SDL_CONTROLLER_BUTTON_DPAD_DOWN: return MK_DOWN;
    case SDL_CONTROLLER_BUTTON_DPAD_LEFT: return MK_LEFT;
    case SDL_CONTROLLER_BUTTON_DPAD_RIGHT: return MK_RIGHT;
    case SDL_CONTROLLER_BUTTON_A: return MK_OK;
    case SDL_CONTROLLER_BUTTON_B: return MK_BACK;
    case SDL_CONTROLLER_BUTTON_Y: return MK_FACTORY;
    case SDL_CONTROLLER_BUTTON_START: case SDL_CONTROLLER_BUTTON_GUIDE:
    case SDL_CONTROLLER_BUTTON_MISC1: return MK_CLOSE;
    default: return -1;
    }
}

/* Stick izquierdo en el menú: como la cruceta, con repetición al mantenerlo */
static int stick_x, stick_y, stick_dir = -1;
static Uint32 stick_next;

static void menu_stick(const SDL_ControllerAxisEvent *a) {
    if (a->axis == SDL_CONTROLLER_AXIS_LEFTX) stick_x = a->value;
    else if (a->axis == SDL_CONTROLLER_AXIS_LEFTY) stick_y = a->value;
    else return;
    int ax = abs(stick_x), ay = abs(stick_y), d = stick_dir;
    if (ax < 10000 && ay < 10000) d = -1;                   /* suelto (con margen) */
    else if (ay >= ax && ay > 16000) d = stick_y < 0 ? MK_UP : MK_DOWN;
    else if (ax > ay && ax > 16000) d = stick_x < 0 ? MK_LEFT : MK_RIGHT;
    if (d == stick_dir) return;
    stick_dir = d;
    if (d >= 0) { menu_result(menu_key(d)); stick_next = SDL_GetTicks() + 400; }
}

static void menu_stick_repeat(void) {
    if (stick_dir < 0) return;
    if (!menu_visible) { stick_dir = -1; return; }
    if ((Sint32)(SDL_GetTicks() - stick_next) >= 0) {
        menu_result(menu_key(stick_dir));
        stick_next = SDL_GetTicks() + 120;
    }
}

/* Aviso en pantalla al cambiar formato, aspecto o silencio (por tecla o menú) */
static void video_message(void) {
    static int last_wide = -1, last_aspect = -1, last_mute = -1;
    char m[128];
    if (last_wide >= 0 && cfg.wide != last_wide) {
        snprintf(m, sizeof m, tr(TXT_MSG_FORMAT), tr(cfg.wide ? TXT_FMT_WIDE : TXT_FMT_43));
        debug_message(m);
    } else if (last_aspect >= 0 && cfg.aspect43 != last_aspect) {
        snprintf(m, sizeof m, tr(TXT_MSG_ASPECT), tr(cfg.aspect43 ? TXT_ASPECT_43 : TXT_ASPECT_SQUARE));
        debug_message(m);
    } else if (last_mute >= 0 && cfg.mute != last_mute) {
        snprintf(m, sizeof m, tr(TXT_MSG_MUTE), tr(cfg.mute ? TXT_YES : TXT_NO));
        debug_message(m);
    }
    last_wide = cfg.wide;
    last_aspect = cfg.aspect43;
    last_mute = cfg.mute;
}

/* Proporción de la imagen en pantalla según formato y aspecto */
static double display_aspect(int wide, int aspect43) {
    double base = aspect43 ? 4.0 / 3.0 : (double)SCREEN_W / SCREEN_H;
    return base * (wide ? WIDE_W : SCREEN_W) / SCREEN_W;
}

/* Al cambiar de 4:3 a 16:9 (o el aspecto), la ventana se ensancha o se
   estrecha para que el juego conserve su tamaño. No se toca en pantalla
   completa ni con la ventana maximizada. */
static void fit_window(void) {
    static int last_wide = -1, last_aspect = -1;
    if (last_wide < 0) { last_wide = cfg.wide; last_aspect = cfg.aspect43; return; }
    if (cfg.wide == last_wide && cfg.aspect43 == last_aspect) return;
    double old_a = display_aspect(last_wide, last_aspect);
    double new_a = display_aspect(cfg.wide, cfg.aspect43);
    last_wide = cfg.wide;
    last_aspect = cfg.aspect43;
    Uint32 flags = SDL_GetWindowFlags(win);
    if (flags & (SDL_WINDOW_FULLSCREEN | SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_MAXIMIZED)) return;
    int w, h, x, y;
    SDL_GetWindowSize(win, &w, &h);
    SDL_GetWindowPosition(win, &x, &y);
    /* tamaño actual del juego dentro de la ventana; lo que sobra se respeta */
    int gh = (int)(w / old_a) < h ? (int)(w / old_a) : h;
    int gw = (int)(gh * old_a + 0.5);
    int nw = w - gw + (int)(gh * new_a + 0.5);
    SDL_Rect area;
    if (SDL_GetDisplayUsableBounds(SDL_GetWindowDisplayIndex(win), &area) == 0) {
        if (nw > area.w) nw = area.w;
        int nx = x - (nw - w) / 2;               /* que crezca hacia los dos lados */
        if (nx + nw > area.x + area.w) nx = area.x + area.w - nw;
        if (nx < area.x) nx = area.x;
        SDL_SetWindowSize(win, nw, h);
        SDL_SetWindowPosition(win, nx, y);
    } else {
        SDL_SetWindowSize(win, nw, h);
    }
}

static void toggle(int *flag, int what) {
    *flag = !*flag;
    char m[128];
    snprintf(m, sizeof m, tr(TXT_MSG_TOGGLE), tr(what), tr(*flag ? TXT_YES : TXT_NO));
    debug_message(m);
}

/* Esc pide confirmación: el juego se para y la siguiente tecla decide
   (Esc o Intro = salir; cualquier otra = seguir). Cerrar la ventana sale sin
   preguntar. */
static int quit_ask;

static void draw_quit_ask(uint32_t *fb) {
    for (int i = 0; i < SCREEN_W * SCREEN_H; i++) fb[i] = (fb[i] >> 3) & 0x1F1F1F;
    const char *a = tr(TXT_H_QUIT_ASK), *b = tr(TXT_H_QUIT_KEYS);
    video_text(fb, (32 - video_text_len(a)) / 2, 12, a, 0xF0F0F0);
    video_text(fb, (32 - video_text_len(b)) / 2, 15, b, 0xF0C020);
}

/* El ratón no pinta nada en el juego: el puntero se oculta y solo vuelve a
   verse un momento si se mueve (para mover o cerrar la ventana) */
static Uint32 mouse_moved;
static void mouse_cursor(int moved) {
    if (moved) { mouse_moved = SDL_GetTicks(); SDL_ShowCursor(SDL_ENABLE); }
    else if (mouse_moved && SDL_GetTicks() - mouse_moved > 2000) { mouse_moved = 0; SDL_ShowCursor(SDL_DISABLE); }
}

/* Acciones de depuración: las mismas desde el teclado, los gatillos del mando
   y la página DEPURACIÓN del menú (DA_* en menu.h). Cada juego hace las suyas. */
static void debug_action(int a) {
    int dr = version_cur()->hw == HW_DIAMRUN;
    if (!cfg.debug || (!version_is_gng() && !dr)) return;
    char m[128];
    /* viendo una grabación, los trucos son los de la grabación */
    if (rec_mode == REC_PLAYING && a != DA_PANEL && a != DA_SAVE && a != DA_LOAD) return;
    switch (a) {
    case DA_PANEL: dbg.panel = !dbg.panel; break;
    case DA_LIVES: toggle(&dbg.inf_lives, TXT_MSG_INF_LIVES); break;
    case DA_TIME: toggle(&dbg.freeze_time, dr ? TXT_MSG_INF_ENERGY : TXT_MSG_FREEZE); break;
    case DA_GOD: toggle(&dbg.god, TXT_MSG_GOD); break;
    case DA_FREECAM: if (!dr) toggle(&dbg.free_cam, TXT_DBG_FREECAM); break;
    case DA_WEAPON:
        if (dr) break;
        /* con el menú abierto el juego está parado y el arma pedida aún no se
           ha puesto: se sigue desde la pedida para poder ir pasando */
        dbg.weapon_req = ((dbg.weapon_req >= 0 ? dbg.weapon_req : board.ram[RAM_WEAPON]) + 1) % NUM_WEAPONS;
        scores_flag(SCORE_TRICKS);
        ach_trick();
        break;
    case DA_DIAM_TAKE: if (dr) dbg.diamond_req = 1; break;
    case DA_DIAM_GIVE: if (dr) dbg.diamond_req = -1; break;
    case DA_SAVE: debug_save_state(state_path()); break;
    case DA_SLOT_NEXT: slot_change(1); break;
    case DA_SLOT_PREV: slot_change(-1); break;
    case DA_LOAD:
        rec_interrupt();
        debug_load_state(state_path());
        apply_dips();
        if (!dr) { scores_flag(SCORE_TRICKS); ach_trick(); }
        break;
    case DA_LEVEL_UP: case DA_LEVEL_DOWN: {
        int n = dr ? DR_NUM_SCENES : NUM_LEVELS;
        dbg.start_level = (dbg.start_level + (a == DA_LEVEL_UP ? 1 : n - 1)) % n;
        snprintf(m, sizeof m, tr(dr ? TXT_MSG_NEXT_SCENE : TXT_MSG_NEXT_LEVEL), dbg.start_level + 1);
        debug_message(m);
        break;
    }
    }
}

/* Gatillos del mando en depuración: LB vidas, RB tiempo (energía), LT modo
   dios, RT arma (en Diamond Run, coger un diamante). Los botones que el
   jugador tenga asignados a una acción del juego no cuentan. */
/* Botones y gatillos del mando: los de la página BOTONES DEL MANDO */
static void pad_debug_code(int code) {
    static const int da[NUM_PADDBG] = { DA_PANEL, DA_LIVES, DA_TIME, DA_GOD, DA_WEAPON, DA_DIAM_TAKE, DA_SAVE, DA_LOAD };
    int a = input_paddbg_find(code);
    if (a >= 0) debug_action(da[a]);
}
static void pad_debug_button(int button) {
    if (input_button_bound(button)) return;
    pad_debug_code(button);
}
static void pad_debug_axis(const SDL_ControllerAxisEvent *e) {
    static int held[2];                 /* LT, RT: cuenta al pasar de la mitad */
    int k = e->axis == SDL_CONTROLLER_AXIS_TRIGGERLEFT ? 0 : e->axis == SDL_CONTROLLER_AXIS_TRIGGERRIGHT ? 1 : -1;
    if (k < 0) return;
    int on = e->value > 16000;
    if (on && !held[k]) pad_debug_code(k ? PADDBG_RT : PADDBG_LT);
    held[k] = on;
}

/* Teclas fuera del menú. Las de depuración solo con el modo depuración. */
static void handle_key(const SDL_KeyboardEvent *k, int *paused) {
    SDL_Scancode sc = k->keysym.scancode;
    SDL_Keycode sym = k->keysym.sym;
    int plus = sym == SDLK_PLUS || sym == SDLK_KP_PLUS || sc == SDL_SCANCODE_PAGEUP;
    int minus = sym == SDLK_MINUS || sym == SDLK_KP_MINUS || sc == SDL_SCANCODE_PAGEDOWN;

    if (sc == SDL_SCANCODE_ESCAPE) quit_ask = 1;
    else if (sc == SDL_SCANCODE_TAB) open_menu();
    else if (sc == SDL_SCANCODE_P) *paused = !*paused;
    else if (sc == SDL_SCANCODE_F2) cfg.aspect43 = !cfg.aspect43;
    else if (sc == SDL_SCANCODE_F4) cfg.wide = !cfg.wide;
    else if (sc == SDL_SCANCODE_F3) reset_board();
    else if (sc == SDL_SCANCODE_M) cfg.mute = !cfg.mute;
    else if (sc == SDL_SCANCODE_F12 || sc == SDL_SCANCODE_PRINTSCREEN) shot_req = 1;
    else if (sc == SDL_SCANCODE_F9) rec_toggle();
    else if (sc == SDL_SCANCODE_F10) play_toggle();
    else if (sc == SDL_SCANCODE_F11 || (sc == SDL_SCANCODE_RETURN && (k->keysym.mod & KMOD_ALT))) {
        cfg.fullscreen = !cfg.fullscreen;
        cfg.fullscreen_once = 0;
        SDL_SetWindowFullscreen(win, cfg.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
    }
    else if (!cfg.debug || (!version_is_gng() && version_cur()->hw != HW_DIAMRUN)) return;
    /* las letras de depuración no cuentan si la tecla es de un jugador */
    else if (input_key_bound(sc) && sc != SDL_SCANCODE_F1 && sc != SDL_SCANCODE_F5 && sc != SDL_SCANCODE_F6 &&
             sc != SDL_SCANCODE_F7) return;
    else if (sc == SDL_SCANCODE_F1) debug_action(DA_PANEL);
    else if (sc == SDL_SCANCODE_L) debug_action(DA_LIVES);
    else if (sc == SDL_SCANCODE_T) debug_action(DA_TIME);
    else if (sc == SDL_SCANCODE_G) debug_action(DA_GOD);
    else if (sc == SDL_SCANCODE_W) debug_action(DA_WEAPON);
    else if (sym == SDLK_KP_DIVIDE || sym == SDLK_SLASH) debug_action(DA_DIAM_TAKE);
    else if (sym == SDLK_KP_MULTIPLY || sym == SDLK_ASTERISK) debug_action(DA_DIAM_GIVE);
    else if (sc == SDL_SCANCODE_F5) debug_action(DA_SAVE);
    else if (sc == SDL_SCANCODE_F7) debug_action(DA_LOAD);
    else if (sc == SDL_SCANCODE_F6) debug_action(k->keysym.mod & KMOD_SHIFT ? DA_SLOT_PREV : DA_SLOT_NEXT);
    else if (plus) debug_action(DA_LEVEL_UP);
    else if (minus) debug_action(DA_LEVEL_DOWN);
}

/* Arrancando otra versión para seguir la partida: a toda velocidad, sin
   sonido y con la pantalla de carga */
static void transfer_frames(void) {
    for (int k = 0; k < 40 && transfer_busy(); k++) {
        transfer_inputs();
        board_frame();
        debug_after_frame();
        transfer_after_frame();
        scores_frame(0, 1);
        ach_frame(0, 1);
        static int16_t drop[2 * 2048];
        while (sound_fetch(drop, 2048) == 2048) {}
    }
    if (transfer_busy()) {
        draw_loading(fb_clean, tr_version_name(version_index()), transfer_progress());
    } else {
        version_loaded();
        video_render(fb_clean);
        loading_off();
        if (boot_notice == 1) boot_notice = 2;
    }
}

static SDL_Rect fit_rect(SDL_Renderer *r, int aspect43, int width) {
    int w, h;
    SDL_GetRendererOutputSize(r, &w, &h);
    /* el ancho de un píxel no cambia con el formato: 16:9 es la imagen de
       4:3 con WIDE_MARGIN píxeles más a cada lado */
    double target = display_aspect(width != SCREEN_W, aspect43);
    SDL_Rect d;
    if ((double)w / h > target) { d.h = h; d.w = (int)(h * target + 0.5); }
    else { d.w = w; d.h = (int)(w / target + 0.5); }
    d.x = (w - d.w) / 2;
    d.y = (h - d.h) / 2;
    return d;
}

/* Scanlines: oscurece la mitad inferior de cada línea original de la imagen.
   Solo tiene sentido si cada línea ocupa al menos 2 píxeles de pantalla. */
static void draw_scanlines(SDL_Renderer *r, SDL_Rect dst, int level) {
    if (dst.h < SCREEN_H * 2) return;
    static SDL_Rect rects[SCREEN_H];
    for (int i = 0; i < SCREEN_H; i++) {
        int y0 = dst.y + i * dst.h / SCREEN_H;
        int y1 = dst.y + (i + 1) * dst.h / SCREEN_H;
        int dark = (y1 - y0) / 2;
        rects[i] = (SDL_Rect){ dst.x, y1 - dark, dst.w, dark };
    }
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(r, 0, 0, 0, level == 1 ? 80 : 160);
    SDL_RenderFillRects(r, rects, SCREEN_H);
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
}

/* CRT: la imagen se genera ya al tamaño exacto del área de juego (la misma
   que sin efectos, para que el juego no encoja al activarlo). Por encima de
   6 píxeles por línea se genera a 1344 líneas y la tarjeta la escala. */
#define CRT_MAX_H (SCREEN_H * 6)
static void present_crt(SDL_Renderer *r, SDL_Rect dst, const uint32_t *src, int sw) {
    static SDL_Texture *t;
    static uint32_t *buf;
    static int tw, th;
    if (dst.w <= 0 || dst.h <= 0) return;
    int h = dst.h > CRT_MAX_H ? CRT_MAX_H : dst.h;
    int w = (int)((double)dst.w * h / dst.h + 0.5);
    if (w != tw || h != th || !t) {
        if (t) SDL_DestroyTexture(t);
        free(buf);
        t = SDL_CreateTexture(r, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STREAMING, w, h);
        buf = malloc(sizeof *buf * (size_t)w * h);
        tw = w; th = h;
        if (!t || !buf) { tw = th = 0; return; }
        SDL_SetTextureScaleMode(t, SDL_ScaleModeLinear);   /* solo cuenta si hay que escalar */
    }
    crt_render(src, sw, SCREEN_H, buf, w, h, cfg.scanlines, cfg.crt, cfg.crt_curve);
    SDL_UpdateTexture(t, NULL, buf, w * (int)sizeof(uint32_t));
    SDL_RenderCopy(r, t, NULL, &dst);
}

#define EXIT_NO_GAME 3      /* explained to the player in recomplauncher.json */

int main(int argc, char **argv) {
    /* Not announced yet: it goes in no help, manual or release notes */
    int achievements = 0;
    for (int i = 1; i < argc; )
        if (!strcmp(argv[i], "-a") || !strcmp(argv[i], "--achievements")) {
            achievements = 1;
            for (int k = i; k < argc; k++) argv[k] = argv[k + 1];
            argc--;
        } else i++;
#ifdef GNG_ENGINE
    if (argc > 1 && !strcmp(argv[1], "--prepare")) return setup_cli(argc, argv);
#endif
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
#ifdef GNG_ENGINE
    printf("gng-recomp %s (engine)\n", PORT_VERSION);
#else
    printf("gng-recomp %s\n", PORT_VERSION);
#endif
    for (const char *n = PORT_NOTES; *n; ) {        /* cada línea de las notas, con sangría */
        const char *e = strchr(n, '\n');
        int len = e ? (int)(e - n) : (int)strlen(n);
        printf("  %.*s\n", len, n);
        n += len + (e ? 1 : 0);
    }
    versions_init();
    int have_cfg = config_load() == 0;
    /* Started from the launcher's TV mode: full screen, without changing the setting */
    const char *mode = getenv("RECOMPLAUNCHER_MODE");
    if (mode && !strcmp(mode, "bigpicture") && !cfg.fullscreen) cfg.fullscreen = cfg.fullscreen_once = 1;
    /* Idioma: el de la configuración o, la primera vez, el del sistema */
    if (!cfg.language[0] || lang_select(cfg.language) < 0) {
        snprintf(cfg.language, sizeof cfg.language, "%s", lang_default());
        lang_select(cfg.language);
    }
#ifdef GNG_ENGINE
    /* New ROMs in the 'roms' folder? The language file has the names of the versions: read it again */
    if (setup_roms_folder()) { versions_init(); lang_select(cfg.language); }
    if (!gng_nversions) {
        char m[2000];
        const char *why = setup_problem();
        snprintf(m, sizeof m, "%s\n\n%s%s%s", tr(TXT_C_NO_GAME), setup_roms_dir(), *why ? "\n\n" : "", why);
        fprintf(stderr, "%s\n", m);
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_INFORMATION, tr(TXT_WINDOW_TITLE), m, NULL);
        SDL_Quit();
        return EXIT_NO_GAME;
    }
#endif
    if (have_cfg) { printf(tr(TXT_C_CONFIG), config_path()); putchar('\n'); }
    printf(tr(TXT_C_LANGUAGE), lang_name(lang_current()), lang_dir() ? lang_dir() : "-");
    putchar('\n');
    input_load();
    input_save();               /* para que el fichero muestre los controles en uso */
    input_paddbg_load();
    menu_paddbg_text = input_paddbg_text;
    menu_slot_text = slot_text;
    menu_rec_count = rec_count;
    menu_rec_label = rec_label;
    menu_rec_info = rec_info;
    menu_binding_text = input_binding_text;
    menu_debug_action = debug_action;
    scores_init(config_dir());
    /* RecompLauncher shows them itself; ours are only seen with -a */
    if (achievements || ach_link_wanted()) ach_init(config_dir(), achievements);
    if (argc > 2 && !strcmp(argv[1], "--exportar")) return export_cli(argc, argv);
    if (version_select(cfg.version) < 0) return 1;
    snprintf(cfg.version, sizeof cfg.version, "%s", version_cur()->id);
    printf(tr(TXT_C_VERSION), version_cur()->id, tr_version_desc(version_index()));
    putchar('\n');
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");    /* píxeles nítidos */
    win = SDL_CreateWindow(tr(TXT_WINDOW_TITLE),
                                       SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       SCREEN_H * 4 * 4 / 3 * (cfg.wide ? WIDE_W : SCREEN_W) / SCREEN_W, SCREEN_H * 4,
                                       SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI |
                                       (cfg.fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0));
    SDL_Renderer *ren = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED) : NULL;
    renderer = ren;
    apply_vsync();
    SDL_Texture *tex = ren ? SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888,
                                               SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H) : NULL;
    SDL_Texture *tex_wide = tex ? SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888,
                                                    SDL_TEXTUREACCESS_STREAMING, WIDE_W, SCREEN_H) : NULL;
    if (!tex || !tex_wide) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    input_open_pads();
    if (argc > 1 && !strcmp(argv[1], "--grabar")) rec_toggle();   /* grabar desde el encendido (prueba larga contra MAME) */
    else if (argc > 1) play_file(argv[1]);   /* gng FICHERO.gnginp: ver esa grabación */
    SDL_ShowCursor(SDL_DISABLE);        /* ver mouse_cursor */

    /* Audio: 48 kHz, 16 bits, estéreo (en modo MONO los dos canales son
       iguales). Cada frame encolamos lo que ha generado la placa (~805 pares). */
    SDL_AudioSpec want, have;
    SDL_zero(want);
    want.freq = SOUND_RATE;
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 512;
    audio = SDL_OpenAudioDevice(NULL, 0, &want, &have, 0);
    if (!audio) { fprintf(stderr, tr(TXT_C_NO_AUDIO), SDL_GetError()); fputc('\n', stderr); }
    else SDL_PauseAudioDevice(audio, 0);
    apply_dips();
    set_cpu_speed();
    sound_set_output(cfg.stereo, cfg.hq_sound);
    set_title();
    if (!cfg.debug) debug_off();
    int paused = 0;
    const Uint64 freq = SDL_GetPerformanceFrequency();
    const double frame_ticks = freq / FRAME_HZ;
    double next = (double)SDL_GetPerformanceCounter();

    puts(tr(TXT_C_HELP_1));
    puts(tr(TXT_C_HELP_2));
    puts(tr(TXT_C_HELP_3));
    puts(tr(TXT_C_HELP_4));

    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            int cp, ca;
            if (e.type == SDL_QUIT) running = 0;
            else if (e.type == SDL_MOUSEMOTION) mouse_cursor(1);
            else if (exporting) {       /* exportando: solo Esc (o B del mando) para cancelar */
                if ((e.type == SDL_KEYDOWN && e.key.keysym.scancode == SDL_SCANCODE_ESCAPE) ||
                    (e.type == SDL_CONTROLLERBUTTONDOWN && e.cbutton.button == SDL_CONTROLLER_BUTTON_B)) {
                    export_cancel();
                    export_end(1);
                }
            }
            else if (input_device_event(&e)) {}
            else if (e.type == SDL_CONTROLLERBUTTONUP) input_pad_event(&e);     /* moneda/empezar al soltar */
            else if (e.type == SDL_CONTROLLERAXISMOTION) {
                if (menu_visible && menu_paddbg_capturing(&ca)) {      /* gatillo para la depuración */
                    if (input_paddbg_capture(ca, &e)) { menu_capture_done(); input_paddbg_save(); }
                }
                else if (menu_visible) menu_stick(&e.caxis);
                else if (!quit_ask) pad_debug_axis(&e.caxis);
            }
            else if (quit_ask && e.type == SDL_KEYDOWN && !e.key.repeat) {
                SDL_Scancode s = e.key.keysym.scancode;
                if (s == SDL_SCANCODE_ESCAPE || s == SDL_SCANCODE_RETURN || s == SDL_SCANCODE_KP_ENTER) running = 0;
                quit_ask = 0;
            }
            else if (quit_ask && e.type == SDL_CONTROLLERBUTTONDOWN) {
                if (e.cbutton.button == SDL_CONTROLLER_BUTTON_A) running = 0;   /* A = sí; otro = no */
                quit_ask = 0;
            }
            else if (menu_visible && menu_paddbg_capturing(&ca) &&
                     (e.type == SDL_KEYDOWN || e.type == SDL_CONTROLLERBUTTONDOWN)) {
                /* botón del mando para una acción de depuración */
                if (input_paddbg_capture(ca, &e)) { menu_capture_done(); input_paddbg_save(); }
            }
            else if (menu_visible && menu_capturing(&cp, &ca) &&
                     (e.type == SDL_KEYDOWN || e.type == SDL_CONTROLLERBUTTONDOWN)) {
                /* página de controles: esta tecla o botón es la nueva asignación */
                if (input_capture(cp, ca, &e)) { menu_capture_done(); input_save(); }
            }
            else if (rec_mode == REC_PLAYING && !menu_visible &&
                     ((e.type == SDL_KEYDOWN && !e.key.repeat) || e.type == SDL_CONTROLLERBUTTONDOWN) &&
                     player_event(&e, &paused)) {}
            else if (menu_visible && (e.type == SDL_CONTROLLERBUTTONDOWN ||
                                      (e.type == SDL_KEYDOWN && e.key.keysym.scancode != SDL_SCANCODE_F11))) {
                /* Con el menú abierto las teclas y botones son para él (F12: captura con el menú) */
                if (e.type == SDL_KEYDOWN && (e.key.keysym.scancode == SDL_SCANCODE_F12 ||
                                              e.key.keysym.scancode == SDL_SCANCODE_PRINTSCREEN)) { shot_req = 2; continue; }
                int k = menu_key_from_event(&e);
                if (k >= 0) menu_result(menu_key(k));
            }
            else if (e.type == SDL_CONTROLLERBUTTONDOWN) {
                int r = input_pad_event(&e);        /* moneda, empezar (al soltar) */
                if (r == 2) open_menu();            /* Select+Start */
                else if (e.cbutton.button == SDL_CONTROLLER_BUTTON_GUIDE ||
                         e.cbutton.button == SDL_CONTROLLER_BUTTON_MISC1) { input_pad_forget(); open_menu(); }
                else if (!r) {
                    if (e.cbutton.button == SDL_CONTROLLER_BUTTON_A) input_direct_start(input_pad_player(e.cbutton.which));
                    pad_debug_button(e.cbutton.button);
                }
            }
            else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                if (!input_press_event(&e)) handle_key(&e.key, &paused);
            }
        }

        mouse_cursor(0);
        menu_stick_repeat();
        ach_service();
        {   /* al cerrar el menú o la pregunta de salir */
            static int was_over;
            int over = menu_visible || quit_ask;
            if (was_over && !over) input_block_held();
            was_over = over;
        }
        if (exporting) {
            export_tick();
        } else if (!paused && !menu_visible && !quit_ask && transfer_busy()) {
            if (rec_mode != REC_IDLE) rec_interrupt();
            transfer_frames();
        } else if (!paused && !menu_visible && !quit_ask && rec_mode == REC_PLAYING && play_speed != PLAY_X1) {
            player_run(&paused);
        } else if (!paused && !menu_visible && !quit_ask)
          for (int runs = cfg.vsync ? vsync_frames_due(frame_ticks, freq) : 1; runs > 0; runs--) {
            wide_objects = cfg.wide && !cfg.wide_original;
            wide_fix = 0;                               /* el modo B de antes: solo al ver sus grabaciones */
            input_read();
            if (!rec_frame()) debug_message(tr(TXT_MSG_PLAY_END));   /* la grabación ha terminado: sigue el jugador */
            board_frame();
            debug_after_frame();
            if (transfer_after_frame()) {                   /* cambio de versión normal */
                if (rec_mode != REC_IDLE) rec_interrupt();  /* la grabación es de la versión de antes */
                version_loaded();
            }
            if (scores_blocked && rec_mode != REC_PLAYING && board.ram[RAM_MODE] != MODE_GAME) scores_blocked = 0;
            if (!scores_blocked) {              /* en silencio */
                scores_frame(cfg.fast_cpu, 0);
                ach_frame(cfg.fast_cpu, 0);
            }
            video_render(fb_clean);
            loading_off();
            if (board.frame >= BOOT_FRAMES + 200 && boot_notice == 1) boot_notice = 2;   /* ya no */
#ifdef GNG_ENGINE
            static int told;            /* once, when the board has finished its start-up test */
            if (!told && board.frame >= BOOT_FRAMES + 200) {
                told = 1;
                if (*setup_notice()) debug_message_long(setup_notice());
            }
#endif
            /* test de arranque de la placa: pantalla de carga en vez de negro */
            if (board.frame < BOOT_FRAMES + 200 && frame_is_black(fb_clean))
                draw_loading(fb_clean, tr_version_name(version_index()), (int)board.frame * 100 / BOOT_FRAMES);
            queue_audio();
        }
        fit_window();
        if (!menu_visible) video_message();
        /* La imagen del juego + el panel encima (también en pausa) */
        memcpy(fb, fb_clean, sizeof fb);
        debug_draw(fb);
        if (!menu_visible) ach_draw_notice(fb);
        if (rec_mode != REC_IDLE) {
            /* contador de la grabación: tiempo de juego y frame (el mismo
               número al grabar y al reproducir, para decir dónde pasa algo) */
            unsigned f = rec_frames(), s = (unsigned)(f / 59.637);
            char tag[48];
            if (rec_mode == REC_RECORDING) {
                snprintf(tag, sizeof tag, "REC %u:%02u  F %u", s / 60, s % 60, f);
                debug_draw_tag(fb, tag, 0xFF4040, NULL);
            } else {
                unsigned t = (unsigned)(play_total() / 59.637);
                snprintf(tag, sizeof tag, "PLAY %u:%02u/%u:%02u  F %u", s / 60, s % 60, t / 60, t % 60, f);
                debug_draw_tag(fb, tag, 0x60FF60, player_status(paused));
            }
        }
        menu_draw(fb);
        if (quit_ask) draw_quit_ask(fb);
        if (exporting) draw_export(fb);
        int width = SCREEN_W;
        if (cfg.wide) {
            /* 16:9: el centro es la imagen de siempre (con menú y avisos);
               los márgenes, más escenario (o negro donde no se sabe) */
            width = WIDE_W;
            video_render_margins(fb_wide, !transfer_busy());
            loading_margins(fb_wide);       /* fondo de carga en los márgenes */
            for (int y = 0; y < SCREEN_H; y++) {
                uint32_t *row = fb_wide + y * WIDE_W;
                memcpy(row + WIDE_MARGIN, fb + y * SCREEN_W, SCREEN_W * sizeof(uint32_t));
                if (menu_visible || quit_ask)   /* oscurecidos como el juego */
                    for (int x = 0; x < WIDE_MARGIN; x++) {
                        row[x] = (row[x] >> 3) & 0x1F1F1F;
                        row[WIDE_MARGIN + SCREEN_W + x] = (row[WIDE_MARGIN + SCREEN_W + x] >> 3) & 0x1F1F1F;
                    }
            }
            if (shot_req == 2) save_shot(fb_wide, WIDE_W);      /* con el menú */
            else if (shot_req) {    /* captura: sin panel, menú ni avisos */
                static uint32_t shot[WIDE_W * SCREEN_H];
                memcpy(shot, fb_wide, sizeof shot);
                for (int y = 0; y < SCREEN_H; y++)
                    memcpy(shot + y * WIDE_W + WIDE_MARGIN, fb_clean + y * SCREEN_W, SCREEN_W * sizeof(uint32_t));
                save_shot(shot, WIDE_W);
            }
            SDL_UpdateTexture(tex_wide, NULL, fb_wide, WIDE_W * sizeof(uint32_t));
        } else {
            if (shot_req) save_shot(shot_req == 2 ? fb : fb_clean, SCREEN_W);
            SDL_UpdateTexture(tex, NULL, fb, SCREEN_W * sizeof(uint32_t));
        }
        shot_req = 0;
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);
        SDL_Rect dst = fit_rect(ren, cfg.aspect43, width);
        if (cfg.crt || cfg.crt_curve) present_crt(ren, dst, cfg.wide ? fb_wide : fb, width);
        else {
            SDL_RenderCopy(ren, cfg.wide ? tex_wide : tex, NULL, &dst);
            if (cfg.scanlines) draw_scanlines(ren, dst, cfg.scanlines);
        }
        SDL_RenderPresent(ren);

        /* Con VSync espera el propio monitor al presentar; por si el driver no
           lo respeta, nunca más de un refresco por milisegundo */
        if (cfg.vsync) {
            static Uint32 last_present;
            if (SDL_GetTicks() == last_present) SDL_Delay(1);
            last_present = SDL_GetTicks();
            next = (double)SDL_GetPerformanceCounter();
            continue;
        }
        /* Mantener los 59,637 frames por segundo de la placa */
        next += frame_ticks;
        double now = (double)SDL_GetPerformanceCounter();
        if (next > now) {
            double ms = (next - now) * 1000.0 / freq;
            if (ms > 2) SDL_Delay((Uint32)(ms - 1));
            while ((double)SDL_GetPerformanceCounter() < next) { }
        } else if (now - next > frame_ticks * 5) {
            next = now;     /* nos hemos retrasado mucho (ventana movida, etc.) */
        }
    }

    ach_end();
    rec_stop();         /* la grabación en curso queda guardada */
    config_save();      /* F2, M, F11... también se recuerdan */
    if (audio) SDL_CloseAudioDevice(audio);
    input_close_pads();
    SDL_DestroyTexture(tex);
    SDL_DestroyTexture(tex_wide);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
