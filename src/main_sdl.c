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
 *   P               pausa
 *   F2              aspecto: 4:3 de monitor arcade / píxeles cuadrados
 *   F3              reiniciar la placa
 *   F11, Alt+Intro  pantalla completa
 *   Esc             salir
 *
 * Mando (SDL GameController, p. ej. Xbox/PlayStation):
 *   cruceta o stick izq. = mover, A = saltar, X o B = disparar,
 *   Start = empezar, Select/Back = moneda.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <SDL.h>

#include "cpu.h"
#include "runtime.h"
#include "video.h"

#define FRAME_HZ 59.637
#define STICK_DEADZONE 12000

static uint8_t maincpu[0x18000];
static uint32_t fb[SCREEN_W * SCREEN_H];
static SDL_GameController *pad;

/* Bits de los puertos de entrada (activos a nivel bajo en la placa) */
enum { IN_RIGHT = 0x01, IN_LEFT = 0x02, IN_DOWN = 0x04, IN_UP = 0x08,
       IN_FIRE = 0x10, IN_JUMP = 0x20 };
enum { SYS_START1 = 0x01, SYS_START2 = 0x02, SYS_SERVICE = 0x20,
       SYS_COIN1 = 0x40, SYS_COIN2 = 0x80 };

static int load_file(const char *path, void *buf, size_t size) {
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    size_t n = fread(buf, 1, size, f);
    fclose(f);
    return n == size ? 0 : -1;
}

static void open_pad(void) {
    for (int i = 0; i < SDL_NumJoysticks() && !pad; i++)
        if (SDL_IsGameController(i)) {
            pad = SDL_GameControllerOpen(i);
            if (pad) printf("Mando: %s\n", SDL_GameControllerName(pad));
        }
}

static void read_inputs(void) {
    const Uint8 *k = SDL_GetKeyboardState(NULL);
    uint8_t p1 = 0, sys = 0;

    if (k[SDL_SCANCODE_RIGHT]) p1 |= IN_RIGHT;
    if (k[SDL_SCANCODE_LEFT]) p1 |= IN_LEFT;
    if (k[SDL_SCANCODE_DOWN]) p1 |= IN_DOWN;
    if (k[SDL_SCANCODE_UP]) p1 |= IN_UP;
    if (k[SDL_SCANCODE_LCTRL] || k[SDL_SCANCODE_Z]) p1 |= IN_FIRE;
    if (k[SDL_SCANCODE_LALT] || k[SDL_SCANCODE_X]) p1 |= IN_JUMP;
    if (k[SDL_SCANCODE_1]) sys |= SYS_START1;
    if (k[SDL_SCANCODE_2]) sys |= SYS_START2;
    if (k[SDL_SCANCODE_5]) sys |= SYS_COIN1;
    if (k[SDL_SCANCODE_6]) sys |= SYS_COIN2;
    if (k[SDL_SCANCODE_9]) sys |= SYS_SERVICE;

    if (pad) {
        Sint16 ax = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTX);
        Sint16 ay = SDL_GameControllerGetAxis(pad, SDL_CONTROLLER_AXIS_LEFTY);
        if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_RIGHT) || ax > STICK_DEADZONE) p1 |= IN_RIGHT;
        if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_LEFT) || ax < -STICK_DEADZONE) p1 |= IN_LEFT;
        if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_DOWN) || ay > STICK_DEADZONE) p1 |= IN_DOWN;
        if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_DPAD_UP) || ay < -STICK_DEADZONE) p1 |= IN_UP;
        if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_A)) p1 |= IN_JUMP;
        if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_X) ||
            SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_B)) p1 |= IN_FIRE;
        if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_START)) sys |= SYS_START1;
        if (SDL_GameControllerGetButton(pad, SDL_CONTROLLER_BUTTON_BACK)) sys |= SYS_COIN1;
    }
    /* Izquierda+derecha o arriba+abajo a la vez no existen en un joystick real */
    if ((p1 & (IN_LEFT | IN_RIGHT)) == (IN_LEFT | IN_RIGHT)) p1 &= ~(IN_LEFT | IN_RIGHT);
    if ((p1 & (IN_UP | IN_DOWN)) == (IN_UP | IN_DOWN)) p1 &= ~(IN_UP | IN_DOWN);

    board.in_p1 = (uint8_t)~p1;
    board.in_p2 = 0xFF;
    board.in_system = (uint8_t)~sys;
}

static SDL_Rect fit_rect(SDL_Renderer *r, int aspect43) {
    int w, h;
    SDL_GetRendererOutputSize(r, &w, &h);
    double target = aspect43 ? 4.0 / 3.0 : (double)SCREEN_W / SCREEN_H;
    SDL_Rect d;
    if ((double)w / h > target) { d.h = h; d.w = (int)(h * target + 0.5); }
    else { d.w = w; d.h = (int)(w / target + 0.5); }
    d.x = (w - d.w) / 2;
    d.y = (h - d.h) / 2;
    return d;
}

int main(int argc, char **argv) {
    (void)argc; (void)argv;
    if (load_file("build/maincpu.bin", maincpu, sizeof maincpu) || video_init("build/gfx.bin")) {
        fprintf(stderr, "Faltan build/maincpu.bin o build/gfx.bin: ejecuta 'make' desde la raíz del proyecto.\n");
        return 1;
    }
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "0");    /* píxeles nítidos */
    SDL_Window *win = SDL_CreateWindow("Ghosts'n Goblins (recompilado)",
                                       SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       SCREEN_H * 4 * 4 / 3, SCREEN_H * 4,
                                       SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI);
    SDL_Renderer *ren = win ? SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED) : NULL;
    SDL_Texture *tex = ren ? SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888,
                                               SDL_TEXTUREACCESS_STREAMING, SCREEN_W, SCREEN_H) : NULL;
    if (!tex) {
        fprintf(stderr, "SDL: %s\n", SDL_GetError());
        return 1;
    }
    open_pad();

    board_init(maincpu);
    int running = 1, paused = 0, aspect43 = 1, fullscreen = 0;
    const Uint64 freq = SDL_GetPerformanceFrequency();
    const double frame_ticks = freq / FRAME_HZ;
    double next = (double)SDL_GetPerformanceCounter();

    printf("Monedas: 5   Empezar: 1   Mover: flechas   Disparar: Ctrl/Z   Saltar: Alt/X\n");
    printf("P pausa, F2 aspecto, F3 reiniciar, F11 pantalla completa, Esc salir\n");

    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) running = 0;
            else if (e.type == SDL_CONTROLLERDEVICEADDED && !pad) open_pad();
            else if (e.type == SDL_CONTROLLERDEVICEREMOVED && pad) {
                SDL_GameControllerClose(pad);
                pad = NULL;
                open_pad();
            } else if (e.type == SDL_KEYDOWN && !e.key.repeat) {
                SDL_Scancode sc = e.key.keysym.scancode;
                if (sc == SDL_SCANCODE_ESCAPE) running = 0;
                else if (sc == SDL_SCANCODE_P) paused = !paused;
                else if (sc == SDL_SCANCODE_F2) aspect43 = !aspect43;
                else if (sc == SDL_SCANCODE_F3) board_init(maincpu);
                else if (sc == SDL_SCANCODE_F11 ||
                         (sc == SDL_SCANCODE_RETURN && (e.key.keysym.mod & KMOD_ALT))) {
                    fullscreen = !fullscreen;
                    SDL_SetWindowFullscreen(win, fullscreen ? SDL_WINDOW_FULLSCREEN_DESKTOP : 0);
                }
            }
        }

        if (!paused) {
            read_inputs();
            board_frame();
            video_render(fb);
            SDL_UpdateTexture(tex, NULL, fb, SCREEN_W * sizeof(uint32_t));
        }
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 255);
        SDL_RenderClear(ren);
        SDL_Rect dst = fit_rect(ren, aspect43);
        SDL_RenderCopy(ren, tex, NULL, &dst);
        SDL_RenderPresent(ren);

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

    if (pad) SDL_GameControllerClose(pad);
    SDL_DestroyTexture(tex);
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
