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
};

extern int menu_visible;

void menu_open(void);
int menu_key(int key);              /* devuelve una combinación de MENU_* */
void menu_draw(uint32_t *fb);       /* encima de la imagen del juego */

/* Controles: el frontend da el texto de cada asignación y hace la captura */
extern const char *(*menu_binding_text)(int player, int act, char *buf, size_t n);
int menu_capturing(int *player, int *act);   /* 1 si espera una tecla o botón */
void menu_capture_done(void);
int menu_ctrl_player(void);

#endif
