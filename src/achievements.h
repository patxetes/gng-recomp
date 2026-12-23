#ifndef GNG_ACHIEVEMENTS_H
#define GNG_ACHIEVEMENTS_H

#include <stdint.h>

/* Everything here does nothing until ach_init() is called */
extern int ach_on;
/* 1 if our notices and our page are to be seen: not when RecompLauncher shows its own.
   The file is always kept up to date */
int ach_visible(void);

/* Loads the file from that folder. notify: show our own notice on the screen */
void ach_init(const char *dir, int notify);
/* After each frame of the board, as scores_frame(). It only reads its RAM */
void ach_frame(int fast, int transfer);
void ach_trick(void);                   /* cheat or loaded state in the current game */
void ach_service(void);                 /* always, once per loop: talks to RecompLauncher */
void ach_end(void);                     /* when leaving */
void ach_draw_notice(uint32_t *fb);

/* Page of the menu */
const char *ach_menu_label(void);
const char *ach_menu_help(void);
void ach_page_open(void);
int ach_page_key(int key);              /* MK_* of menu.h; 0 if it is for the menu */
void ach_page_draw(uint32_t *fb);

#endif
