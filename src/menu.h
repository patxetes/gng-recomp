#ifndef GNG_MENU_H
#define GNG_MENU_H

#include <stdint.h>
#include <stddef.h>

/* Menú de configuración (Tab en el teclado, botón central del mando) */

/* MK_BACK sube un nivel (Esc, B); MK_CLOSE cierra el menú entero (Tab, botón central) */
enum { MK_UP, MK_DOWN, MK_LEFT, MK_RIGHT, MK_OK, MK_BACK, MK_CLOSE, MK_FACTORY };

/* Lo que el frontend tiene que hacer después de una tecla */
enum {
    MENU_NOTHING   = 0,
    MENU_CLOSED    = 1,     /* se ha cerrado: guardar la configuración */
    MENU_RESET     = 2,     /* reiniciar la placa */
    MENU_VIDEO     = 4,     /* aplicar pantalla completa */
    MENU_QUIT      = 8,
    MENU_DEBUG     = 16,    /* se ha cambiado el modo depuración */
    MENU_VERSION   = 32,    /* se ha elegido la versión cfg.version */
    MENU_CPU       = 64,    /* cambiar la velocidad del procesador */
    MENU_SOUND     = 128,   /* aplicar la salida de sonido (estéreo, calidad) */
    MENU_LANGUAGE  = 256,   /* se ha cambiado de idioma */
    MENU_CONTROLS  = 512,   /* controles cambiados: guardarlos */
    MENU_CTRL_DEFAULT = 1024, /* controles por defecto para menu_ctrl_player() */
    MENU_VSYNC     = 2048,  /* aplicar el VSync */
    MENU_PADDBG_DEFAULT = 4096, /* botones de depuración del mando por defecto */
    MENU_REC       = 8192,  /* empezar o parar la grabación de la partida */
    MENU_PLAY      = 16384, /* ver la última grabación (o pararla) */
    MENU_EXPORT    = 32768, /* exportar a vídeo la grabación elegida en VER */
    MENU_LINK      = 65536, /* open the project website */
};

extern int menu_visible;

void menu_open(void);
int menu_key(int key);              /* devuelve una combinación de MENU_* */
void menu_draw(uint32_t *fb);       /* encima de la imagen del juego */

/* Controles: el frontend da el texto de cada asignación y hace la captura */
extern const char *(*menu_binding_text)(int player, int act, char *buf, size_t n);

/* Acciones de depuración (teclas, gatillos del mando y página DEPURACIÓN del
   menú): las hace el frontend con menu_debug_action */
enum { DA_PANEL, DA_LIVES, DA_TIME, DA_GOD, DA_WEAPON, DA_LEVEL_UP, DA_LEVEL_DOWN,
       DA_DIAM_TAKE, DA_DIAM_GIVE, DA_SAVE, DA_LOAD, DA_SLOT_NEXT, DA_SLOT_PREV, DA_FREECAM };
extern void (*menu_debug_action)(int action);
int menu_capturing(int *player, int *act);   /* 1 si espera una tecla o botón */
void menu_capture_done(void);
int menu_paddbg_capturing(int *action);     /* 1 si espera el botón de una acción de depuración */
extern const char *(*menu_paddbg_text)(int action);
/* Ranura de los estados: valor ("3 VACÍA") y ayuda ("GUARDADA EL...") */
extern const char *(*menu_slot_text)(int help);
/* Selector de grabaciones (SISTEMA > VER GRABACIÓN), de la más nueva a la más vieja */
extern int (*menu_rec_count)(void);
extern const char *(*menu_rec_label)(int i);   /* "08-12 20:25" */
extern const char *(*menu_rec_info)(int i);    /* "GNGB  1:23" */
int menu_rec_selected(void);                   /* la elegida (con MENU_PLAY) */
int menu_ctrl_player(void);

#endif
