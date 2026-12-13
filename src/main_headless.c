/*
 * main_headless.c - Ejecuta el juego recompilado sin pantalla ni sonido.
 *
 *   build/gng_headless N salida.bin [N2 salida2.bin ...]
 *   build/gng_headless --film HASTA CADA carpeta [guion.txt]
 *   build/gng_headless --render captura.bin salida.ppm   (prueba de src/video.c)
 *   build/gng_headless --wav HASTA salida.wav [guion.txt]  (graba el sonido)
 *   ... --latch comandos.txt   (al final: inyecta comandos de sonido, "FRAME HEX")
 *   ... --nivel N               (al final: la partida empieza en el nivel N)
 * Modo --ramframes DESDE HASTA salida.bin [guion]: RAM 0000-1fff en cada
 * vblank, para comparar con mame/ram_frames.lua (tools/compare_ram_frames.py).
 * Modo --ciclos HASTA salida.txt [guion]: registros del 6809 al final de cada
 * frame, para comparar con mame/ciclos.lua (tools/compare_ciclos.py).
 *   ... --version ID            (en cualquier sitio: gngb, gngt, makaimurg, gngbl...)
 *   ... --salida M --hq        (en cualquier sitio: 0 mono, 1 estéreo, 2 amplio;
 *                                --hq remuestreo de calidad alta)
 *   ... --dsw D1D2              (en cualquier sitio: DIP switches en hex, p.ej. FFFF;
 *                                por defecto DFFB, los de fábrica)
 *
 * El modo --film guarda una captura cada CADA frames hasta el frame HASTA
 * (carpeta/f00000.bin, ...); tools/film.py las convierte en un GIF animado.
 *
 * El guion (opcional) simula pulsaciones, una por línea:
 *     DESDE HASTA TECLAS        p. ej.   1000 1010 c   (moneda)
 * Teclas: c moneda, s empezar, r l u d direcciones, f disparar, j saltar.
 * Líneas que empiezan por # se ignoran.
 *
 * Ejecuta frames y, al llegar al frame N, guarda una captura en el mismo
 * formato que mame/dump_frame.lua, para dibujarla con tools/render_frame.py.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "cpu.h"
#include "runtime.h"
#include "video.h"
#include "sound.h"
#include "debug.h"
#include "replay.h"
#include "export.h"
#include "version.h"
#include "port_version.h"


typedef struct { unsigned from, to; char keys[16]; } press_t;
static press_t script[512];
static int nscript;

static void load_script(const char *path) {
    FILE *f = fopen(path, "r");
    char line[128];
    if (!f) { fprintf(stderr, "No encuentro el guion %s\n", path); exit(1); }
    while (fgets(line, sizeof line, f) && nscript < 512) {
        press_t *p = &script[nscript];
        if (line[0] == '#') continue;
        if (sscanf(line, "%u %u %15s", &p->from, &p->to, p->keys) == 3) nscript++;
    }
    fclose(f);
}

/* Comandos de sonido inyectados: "FRAME HEX" por línea (opción --latch) */
static unsigned latch_frame[1024];
static uint8_t latch_value[1024];
static int nlatch;

static void load_latch(const char *path) {
    FILE *f = fopen(path, "r");
    char line[128];
    unsigned fr, v;
    if (!f) { fprintf(stderr, "No encuentro %s\n", path); exit(1); }
    while (fgets(line, sizeof line, f) && nlatch < 1024)
        if (line[0] != '#' && sscanf(line, "%u %x", &fr, &v) == 2) {
            latch_frame[nlatch] = fr;
            latch_value[nlatch++] = (uint8_t)v;
        }
    fclose(f);
}

static void apply_latch(unsigned frame) {
    for (int i = 0; i < nlatch; i++)
        if (latch_frame[i] == frame) board.sound_latch = latch_value[i];
}

/* --poke AAAA=VV@DESDE-HASTA (en cualquier sitio, varias veces): escribe VV
   en la RAM en cada frame de ese tramo (para investigar variables) */
static struct { unsigned addr, val, from, to; } pokes[32];
static int npokes;

#ifdef GNG_WRLOG
/* --watch AAAA (solo en la compilación de investigación, -DGNG_WRLOG):
   frame, PC y valor de cada escritura en esa dirección */
extern void (*wr_log)(uint16_t a, uint8_t v);
static unsigned watch_addr = 0x10000;
static void watch_wr(uint16_t a, uint8_t v) {
    if (a == watch_addr) printf("w %04x frame %u pc %04x val %02x\n", a, board.frame, dbg_pc, v);
}
#endif

static unsigned level_at_frame, level_at_value;
static unsigned diam_at_frame; static int diam_at_value;    /* --diamantes-en F N */    /* --nivel-en F N: elegir nivel en plena partida */

extern int wide_objects;

static void apply_script(unsigned frame) {
    uint8_t p1 = 0, sys = 0;
    if (getenv("GNG_WIDE")) wide_objects = 1;   /* 16:9 ampliado (objetos en los márgenes) */
    if (getenv("GNG_WIDELOG")) {        /* investigación del 16:9: estado del mapa en cada frame */
        int n, bad;
        video_wide_stats(&n, &bad);
        printf("W %u ok=%d sy=%d sx=%d n=%d bad=%d nivel=%d 064e=%02x\n", frame, video_wide_map_ok(),
               (board.scroll[2] | board.scroll[3] << 8) & 511, (board.scroll[0] | board.scroll[1] << 8) & 511,
               n, bad, board.ram[0x72], board.ram[0x064e]);
    }
    if (level_at_frame && frame == level_at_frame) dbg.start_level = (int)level_at_value - 1;
    if (diam_at_frame && frame == diam_at_frame) dbg.diamond_req = diam_at_value;
    for (int i = 0; i < npokes; i++)
        if (frame >= pokes[i].from && frame <= pokes[i].to) board.ram[pokes[i].addr & 0x1FFF] = (uint8_t)pokes[i].val;
    for (int i = 0; i < nscript; i++) {
        if (frame < script[i].from || frame > script[i].to) continue;
        for (const char *k = script[i].keys; *k; k++)
            switch (*k) {
            case 'c': sys |= 0x40; break;  case 's': sys |= 0x01; break;
            case 'r': p1 |= 0x01; break;   case 'l': p1 |= 0x02; break;
            case 'd': p1 |= 0x04; break;   case 'u': p1 |= 0x08; break;
            case 'f': p1 |= 0x10; break;   case 'j': p1 |= 0x20; break;
            }
    }
    board.in_p1 = (uint8_t)~p1;
    board.in_system = (uint8_t)~sys;
    if (rec_mode != REC_IDLE && !rec_frame()) fprintf(stderr, "fin de la grabación: frame %u\n", frame);
    if (getenv("GNG_FORZAR_SIN_MARGENES")) wide_objects = 0;   /* para comparar grabaciones */
    if (rec_mode == REC_PLAYING && getenv("GNG_RECF") && rec_frames() == (unsigned)atoi(getenv("GNG_RECF")))
        fprintf(stderr, "F %u de la grabación = frame %u\n", rec_frames(), frame);
}

/* --ciclos: registros y suma de la RAM en el momento del vblank (como el
   notificador de frame de MAME, que salta al empezar el vblank) */
static char ciclos_line[128];
static void ciclos_snap(void) {
    unsigned sum = 0;
    for (unsigned a = 0; a < 0x800; a++) sum = (sum + board.ram[a] * (a % 251 + 1)) % 65521;
    snprintf(ciclos_line, sizeof ciclos_line, "%u %04x %02x %02x %04x %04x %04x %04x %02x %02x %05u\n",
             board.frame + (irq_delay > 0 ? 0 : 1), c.pc, c.a, c.b, c.x, c.y, c.u, c.s, c.dp, c.cc, sum);
}

/* --ramframes: RAM de trabajo en el vblank */
static FILE *ram_out;
static unsigned ram_desde, ram_hasta;
static void ram_snap(void) {
    unsigned f = board.frame + (irq_delay > 0 ? 0 : 1);
    if (f < ram_desde || f > ram_hasta) return;
    uint32_t n = f;
    fwrite(&n, 4, 1, ram_out);
    fwrite(board.ram, 1, 0x2000, ram_out);
}

int main(int argc, char **argv) {
    /* --version ID en cualquier posición (por defecto la primera: gngb) */
    const char *version = NULL;
    for (int i = 1; i + 1 < argc; i++)
        if (strcmp(argv[i], "--version") == 0) {
            version = argv[i + 1];
            for (int k = i; k + 2 <= argc; k++) argv[k] = argv[k + 2];
            argc -= 2;
            break;
        }
    for (int i = 1; i + 1 < argc; )
        if (strcmp(argv[i], "--poke") == 0 && npokes < 32) {
            if (sscanf(argv[i + 1], "%x=%x@%u-%u", &pokes[npokes].addr, &pokes[npokes].val,
                       &pokes[npokes].from, &pokes[npokes].to) == 4) npokes++;
            for (int k = i; k + 2 <= argc; k++) argv[k] = argv[k + 2];
            argc -= 2;
        } else i++;
#ifdef GNG_WRLOG
    for (int i = 1; i + 1 < argc; i++)
        if (strcmp(argv[i], "--watch") == 0) {
            watch_addr = (unsigned)strtol(argv[i + 1], NULL, 16);
            wr_log = watch_wr;
            for (int k = i; k + 2 <= argc; k++) argv[k] = argv[k + 2];
            argc -= 2;
            break;
        }
#endif
    /* --dsw D1D2 en cualquier posición (para comparar con capturas antiguas de MAME) */
    int dsw = -1;
    for (int i = 1; i + 1 < argc; i++)
        if (strcmp(argv[i], "--dsw") == 0) {
            dsw = (int)strtol(argv[i + 1], NULL, 16);
            for (int k = i; k + 2 <= argc; k++) argv[k] = argv[k + 2];
            argc -= 2;
            break;
        }
    /* --salida M en cualquier posición: 0 mono (por defecto), 1 estéreo,
       2 estéreo amplio; con 1 o 2, --wav graba en estéreo. --hq: remuestreo sinc */
    int wav_stereo = 0, hq = 0;
    for (int i = 1; i + 1 < argc; i++)
        if (strcmp(argv[i], "--salida") == 0) {
            wav_stereo = atoi(argv[i + 1]);
            for (int k = i; k + 2 <= argc; k++) argv[k] = argv[k + 2];
            argc -= 2;
            break;
        }
    for (int i = 1; i < argc; i++)
        if (strcmp(argv[i], "--hq") == 0) {
            hq = 1;
            for (int k = i; k + 1 <= argc; k++) argv[k] = argv[k + 1];
            argc -= 1;
            break;
        }
    sound_set_output(wav_stereo, hq);
    if (version_select(version) < 0) return 1;
    if (dsw >= 0) { board.dsw1 = (uint8_t)(dsw >> 8); board.dsw2 = (uint8_t)dsw; }
    if (version && strcmp(version, version_cur()->id)) {
        fprintf(stderr, "No está la versión %s; versiones compiladas:", version);
        for (int i = 0; i < gng_nversions; i++) fprintf(stderr, " %s", gng_versions[i].id);
        fprintf(stderr, "\n");
        return 1;
    }
    /* --dios al final: modo dios */
    if (argc >= 2 && strcmp(argv[argc - 1], "--dios") == 0) {
        dbg.god = 1;
        argc -= 1;
    }
    /* --arma N (0-4) al final: fija el arma durante la partida (pruebas) */
    if (argc >= 3 && strcmp(argv[argc - 2], "--arma") == 0) {
        dbg.force_weapon = atoi(argv[argc - 1]);
        argc -= 2;
    }
    for (int i = 1; i + 2 < argc; i++)
        if (strcmp(argv[i], "--nivel-en") == 0) {
            level_at_frame = (unsigned)atoi(argv[i + 1]);
            level_at_value = (unsigned)atoi(argv[i + 2]);
            for (int k = i; k + 3 <= argc; k++) argv[k] = argv[k + 3];
            argc -= 3;
            break;
        }
    for (int i = 1; i < argc; i++)          /* --energia: energía infinita (Diamond Run) */
        if (strcmp(argv[i], "--energia") == 0) {
            dbg.freeze_time = 1;
            for (int k = i; k + 1 <= argc; k++) argv[k] = argv[k + 1];
            argc -= 1;
            break;
        }
    for (int i = 1; i + 2 < argc; i++)
        if (strcmp(argv[i], "--diamantes-en") == 0) {
            diam_at_frame = (unsigned)atoi(argv[i + 1]);
            diam_at_value = atoi(argv[i + 2]);
            for (int k = i; k + 3 <= argc; k++) argv[k] = argv[k + 3];
            argc -= 3;
            break;
        }
    /* --grabar FICHERO / --reproducir FICHERO (en cualquier sitio): partidas
       grabadas como en el port con ventana */
    const char *rec_path = NULL, *play_path = NULL;
    for (int i = 1; i + 1 < argc; i++)
        if (!strcmp(argv[i], "--grabar") || !strcmp(argv[i], "--reproducir")) {
            if (argv[i][2] == 'g') rec_path = argv[i + 1]; else play_path = argv[i + 1];
            for (int k = i; k + 2 <= argc; k++) argv[k] = argv[k + 2];
            argc -= 2;
            i--;
        }
    /* --exportar GRABACIÓN SALIDA [--sin-filtros]: a vídeo (o PNG + WAV) */
    if (argc >= 4 && !strcmp(argv[1], "--exportar")) {
        char id[16];
        if (rec_peek_version(argv[2], id, sizeof id) || version_select(id) < 0) { fprintf(stderr, "grabación?\n"); return 1; }
        export_look_t lk = { 0, 0, 1, 0, 0, 0 };
        if (getenv("GNG_EXPORT_LOOK"))      /* 16:9,aspecto43,scanlines,crt,curvatura (sin ficha) */
            sscanf(getenv("GNG_EXPORT_LOOK"), "%d,%d,%d,%d,%d", &lk.wide, &lk.aspect43, &lk.scanlines, &lk.crt, &lk.curve);
        if (export_start(argv[2], argv[3], !(argc > 4 && !strcmp(argv[4], "--sin-filtros")), &lk)) {
            fprintf(stderr, "No se puede exportar: %s\n", export_error());
            return 1;
        }
        int r, last = -1;
        while ((r = export_step()) > 0)
            if (export_progress() / 100 != last) { last = export_progress() / 100; fprintf(stderr, "%d%%\r", last * 10); }
        if (r < 0) { fprintf(stderr, "Error: %s\n", export_error()); return 1; }
        fprintf(stderr, "%s: %s\n", export_used_ffmpeg() ? "vídeo" : "PNG + WAV (sin ffmpeg)", export_output());
        return 0;
    }
    /* --prueba-larga GRABACIÓN: prueba contra MAME con una partida de verdad.
       La grabación tiene que empezar al encender la placa (gng --grabar).
       Escribe out/entradas_largas.txt (las entradas en cada cambio, para
       mame/prueba_larga.lua) y out/ram_port_largo.bin (la RAM en cada frame,
       como --ramframes). Se para en el primer frame con trucos, procesador
       rápido, objetos en los márgenes del 16:9 o DIP cambiados. */
    if (argc >= 3 && !strcmp(argv[1], "--prueba-larga")) {
        char id[16];
        if (rec_peek_version(argv[2], id, sizeof id) || version_select(id) < 0 || play_start(argv[2])) {
            fprintf(stderr, "No puedo reproducir %s\n", argv[2]);
            return 1;
        }
        if (board.frame != 0) {
            fprintf(stderr, "La grabación empieza en el frame %u, no al encender la placa.\n"
                            "Hazla con: gng --grabar\n", board.frame);
            return 1;
        }
        FILE *ent = fopen("out/entradas_largas.txt", "w");
        ram_out = fopen("out/ram_port_largo.bin", "wb");
        if (!ent || !ram_out) { fprintf(stderr, "No puedo escribir en out/\n"); return 1; }
        ram_desde = 0; ram_hasta = 0xFFFFFFFFu;
        vblank_hook = ram_snap;
        unsigned total = play_total(), n = 0;
        int last[3] = { -1, -1, -1 }, dsw1 = -1, dsw2 = -1;
        const char *why = NULL;
        while (rec_frame()) {
            if (dbg.inf_lives || dbg.freeze_time || dbg.god) why = "trucos (vidas, tiempo o dios)";
            else if (cpu_cycles_frame != CYCLES_PER_FRAME) why = "procesador rápido";
            else if (wide_objects) why = "16:9 ampliado (objetos en los márgenes)";
            else if (dbg.weapon_req >= 0 || dbg.diamond_req || dbg.start_level) why = "trucos (arma o nivel)";
            else if (dsw1 >= 0 && (board.dsw1 != dsw1 || board.dsw2 != dsw2)) why = "DIP cambiados";
            if (why) break;
            if (dsw1 < 0) {
                dsw1 = board.dsw1; dsw2 = board.dsw2;
                fprintf(ent, "# gng-recomp %s, versión %s\n# dsw %02x %02x\n# FRAME SISTEMA P1 P2 (hex, activo a 0)\n",
                        PORT_VERSION, id, dsw1, dsw2);
            }
            if (board.in_system != last[0] || board.in_p1 != last[1] || board.in_p2 != last[2]) {
                fprintf(ent, "%u %02x %02x %02x\n", board.frame, board.in_system, board.in_p1, board.in_p2);
                last[0] = board.in_system; last[1] = board.in_p1; last[2] = board.in_p2;
            }
            board_frame();
            debug_after_frame();
            static int16_t snd[4096];
            while (sound_fetch(snd, 2048) == 2048) {}
            n++;
            if (n % 3600 == 0) fprintf(stderr, "\r%u / %u frames", n, total);
        }
        fprintf(ent, "%u fin\n", board.frame);
        fclose(ent);
        fclose(ram_out);
        if (why) fprintf(stderr, "\nParada en el frame %u: %s.\n", board.frame, why);
        fprintf(stderr, "\r%u frames (%u:%02u de partida), versión %s, DIP %02x %02x\n",
                n, (unsigned)(n / 59.637) / 60, (unsigned)(n / 59.637) % 60, id, dsw1 & 255, dsw2 & 255);
        fprintf(stderr, "out/entradas_largas.txt y out/ram_port_largo.bin listos. En MAME:\n"
                        "  mame %s -rompath roms -plugins -noplugin data -nothrottle -sound none \\\n"
                        "       -video none -autoboot_script mame/prueba_larga.lua\n"
                        "y después: python3 tools/compare_ram_frames.py --resumen out/ram_mame_largo.bin out/ram_port_largo.bin\n", id);
        return 0;
    }
    /* --cargar FICHERO al final: parte de un estado guardado con F5 */
    if (argc >= 3 && strcmp(argv[argc - 2], "--cargar") == 0) {
        if (debug_load_state(argv[argc - 1])) return 1;
        fprintf(stderr, "estado cargado: frame %u\n", board.frame);
        argc -= 2;
    }
    if (play_path) {
        char id[16];
        if (rec_peek_version(play_path, id, sizeof id) || version_select(id) < 0 || play_start(play_path)) {
            fprintf(stderr, "No puedo reproducir %s\n", play_path);
            return 1;
        }
        fprintf(stderr, "reproduciendo %s (%s) desde el frame %u\n", play_path, id, board.frame);
    }
    if (rec_path) {
        if (rec_start(rec_path, getenv("GNG_REC_META") ? getenv("GNG_REC_META") : "fecha=prueba\n")) { fprintf(stderr, "No puedo grabar en %s\n", rec_path); return 1; }
        atexit(rec_stop);
    }
    /* --nivel N (1-7) puede ir al final: la partida empieza en ese nivel */
    if (argc >= 3 && strcmp(argv[argc - 2], "--nivel") == 0) {
        dbg.start_level = atoi(argv[argc - 1]) - 1;
        argc -= 2;
    }
    /* --latch FICHERO puede ir al final de cualquier modo */
    if (argc >= 3 && strcmp(argv[argc - 2], "--latch") == 0) {
        load_latch(argv[argc - 1]);
        argc -= 2;
    }
    if (argc == 4 && strcmp(argv[1], "--render") == 0) {
        /* Carga una captura (de MAME o nuestra) y la dibuja con src/video.c */
        static uint8_t d[5 + 0x200 + 4 + 0x3000];
        static uint32_t fb[SCREEN_W * SCREEN_H];
        FILE *in = fopen(argv[2], "rb");
        if (!in || fread(d, 1, sizeof d, in) != sizeof d || d[4] != 2) { fprintf(stderr, "captura no válida\n"); return 1; }
        fclose(in);
        memcpy(board.palette + 0x100, d + 5, 0x100);      /* 3900-39ff */
        memcpy(board.palette, d + 5 + 0x100, 0x100);      /* 3800-38ff */
        memcpy(board.scroll, d + 5 + 0x200, 4);
        memcpy(board.ram, d + 5 + 0x200 + 4, 0x3000);
        memcpy(board.sprite_buf, board.ram + 0x1E00, 0x200);
        video_render(fb);
        if (getenv("GNG_PANEL")) {          /* prueba del panel de depuración */
            dbg.panel = 1;
            dbg.inf_lives = 1;
            dbg.start_level = 2;
            board.frame = 1234;
            debug_message("ESTADO GUARDADO");
            debug_draw(fb);
        }
        FILE *o = fopen(argv[3], "wb");
        fprintf(o, "P6 %d %d 255\n", SCREEN_W, SCREEN_H);
        for (int i = 0; i < SCREEN_W * SCREEN_H; i++) {
            fputc(fb[i] >> 16, o); fputc(fb[i] >> 8 & 255, o); fputc(fb[i] & 255, o);
        }
        fclose(o);
        return 0;
    }
    if ((argc == 5 || argc == 6) && strcmp(argv[1], "--ramframes") == 0) {
        /* RAM 0000-1fff en cada vblank entre DESDE y HASTA (como mame/ram_frames.lua) */
        unsigned desde = (unsigned)atoi(argv[2]), hasta = (unsigned)atoi(argv[3]);
        ram_out = fopen(argv[4], "wb");
        if (!ram_out) { fprintf(stderr, "No puedo escribir %s\n", argv[4]); return 1; }
        if (argc == 6) load_script(argv[5]);
        ram_desde = desde; ram_hasta = hasta;
        vblank_hook = ram_snap;
        while (board.frame <= hasta) {
            apply_script(board.frame);
            board_frame();
            debug_after_frame();
            static int16_t snd[4096];
            while (sound_fetch(snd, 2048) == 2048) {}
        }
        fclose(ram_out);
        printf("%s: frames %u-%u\n", argv[4], desde, hasta);
        return 0;
    }
    if ((argc == 5 || argc == 6) && strcmp(argv[1], "--anchoppm") == 0) {
        /* Investigación del 16:9: imagen ampliada (PPM) de cada frame entre
           DESDE y HASTA en DIR */
        unsigned desde = (unsigned)atoi(argv[2]), hasta = (unsigned)atoi(argv[3]);
        if (argc == 6) load_script(argv[5]);
        static uint32_t fb[SCREEN_W * SCREEN_H], wide[WIDE_W * SCREEN_H];
        while (board.frame <= hasta) {
            apply_script(board.frame);
            board_frame();
            debug_after_frame();
            static int16_t snd[4096];
            while (sound_fetch(snd, 2048) == 2048) {}
            if (board.frame < desde) continue;
            video_render(fb);
            for (int y = 0; y < SCREEN_H; y++)
                memcpy(wide + y * WIDE_W + WIDE_MARGIN, fb + y * SCREEN_W, SCREEN_W * 4);
            video_render_margins(wide, 1);
            char path[512];
            snprintf(path, sizeof path, "%s/w%05u.ppm", argv[4], board.frame);
            FILE *o = fopen(path, "wb");
            if (!o) { fprintf(stderr, "No puedo escribir %s\n", path); return 1; }
            fprintf(o, "P6 %d %d 255\n", WIDE_W, SCREEN_H);
            for (int i = 0; i < WIDE_W * SCREEN_H; i++) {
                uint8_t px[3] = { (uint8_t)(wide[i] >> 16), (uint8_t)(wide[i] >> 8), (uint8_t)wide[i] };
                fwrite(px, 1, 3, o);
            }
            fclose(o);
        }
        return 0;
    }
    if ((argc == 4 || argc == 5) && strcmp(argv[1], "--ciclos") == 0) {
        /* Registros del 6809 y suma de la RAM al acabar cada frame, en el mismo
           formato que mame/ciclos.lua (para tools/compare_ciclos.py) */
        unsigned until = (unsigned)atoi(argv[2]);
        FILE *o = fopen(argv[3], "w");
        if (!o) { fprintf(stderr, "No puedo escribir %s\n", argv[3]); return 1; }
        if (argc == 5) load_script(argv[4]);
        fprintf(o, "# frame pc a b x y u s dp cc suma_ram\n");
        vblank_hook = ciclos_snap;
        while (board.frame < until) {
            apply_script(board.frame);
            board_frame();
            debug_after_frame();
            fputs(ciclos_line, o);
            static int16_t snd[4096];
            while (sound_fetch(snd, 2048) == 2048) {}
        }
        fclose(o);
        printf("%s: %u frames\n", argv[3], until);
        return 0;
    }
    int film = (argc == 5 || argc == 6) && strcmp(argv[1], "--film") == 0;
    int wav = (argc == 4 || argc == 5) && strcmp(argv[1], "--wav") == 0;
    if (!film && !wav && (argc < 3 || argc % 2 == 0)) {
        fprintf(stderr, "uso: %s FRAME salida.bin [FRAME salida.bin ...]\n", argv[0]);
        return 1;
    }
    if (wav) {
        unsigned until = (unsigned)atoi(argv[2]);
        FILE *w = fopen(argv[3], "wb");
        if (!w) { fprintf(stderr, "No puedo escribir %s\n", argv[3]); return 1; }
        if (argc == 5) load_script(argv[4]);
        uint8_t hdr[44] = {0};
        fwrite(hdr, 1, 44, w);                     /* cabecera provisional */
        static int16_t buf[4096];
        uint32_t total = 0;
        while (board.frame < until) {
            apply_script(board.frame);
            board_frame();
            debug_after_frame();
            apply_latch(board.frame);
            int n = sound_fetch(buf, 2048);
            if (!wav_stereo)                        /* mono: el canal izquierdo (= derecho) */
                for (int i = 0; i < n; i++) buf[i] = buf[2 * i];
            fwrite(buf, 2, (size_t)n * (wav_stereo ? 2 : 1), w);
            total += (uint32_t)n;
        }
        /* Cabecera WAV: PCM 16 bits, mono o estéreo */
        int ch = wav_stereo ? 2 : 1;
        uint32_t rate = SOUND_RATE, bytes = total * 2 * (uint32_t)ch;
        uint8_t h[44] = {'R','I','F','F'};
        uint32_t v;
        v = 36 + bytes; memcpy(h + 4, &v, 4);
        memcpy(h + 8, "WAVEfmt ", 8);
        v = 16; memcpy(h + 16, &v, 4);
        h[20] = 1; h[22] = (uint8_t)ch;
        memcpy(h + 24, &rate, 4);
        v = rate * 2 * (uint32_t)ch; memcpy(h + 28, &v, 4);
        h[32] = (uint8_t)(2 * ch); h[34] = 16;
        memcpy(h + 36, "data", 4);
        memcpy(h + 40, &bytes, 4);
        fseek(w, 0, SEEK_SET);
        fwrite(h, 1, 44, w);
        fclose(w);
        printf("%s: %.1f s de audio (%u bytes enviados al Z80)\n", argv[3], total / (double)SOUND_RATE, board.sound_writes);
        return 0;
    }
    if (film) {
        unsigned until = (unsigned)atoi(argv[2]), every = (unsigned)atoi(argv[3]);
        char path[512];
        if (!every) every = 1;
        if (argc == 6) load_script(argv[5]);
        while (board.frame < until) {
            apply_script(board.frame);
            board_frame();
            debug_after_frame();
            if (board.frame % every == 0) {
                snprintf(path, sizeof path, "%s/f%05u.bin", argv[4], board.frame);
                if (board_dump_frame(path)) { fprintf(stderr, "No puedo escribir %s\n", path); return 1; }
            }
        }
        printf("%u capturas en %s/\n", until / every, argv[4]);
        return 0;
    }
    for (int i = 1; i < argc; i += 2) {
        unsigned target = (unsigned)atoi(argv[i]);
        while (board.frame < target) board_frame();
        board_dump_frame(argv[i + 1]);
        printf("frame %u -> %s (pc=%04x, banco %d, %u bytes al sonido)\n",
               board.frame, argv[i + 1], c.pc, board.bank, board.sound_writes);
    }
    return 0;
}
