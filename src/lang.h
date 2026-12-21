#ifndef GNG_LANG_H
#define GNG_LANG_H

/* Idiomas del port (menú, avisos, panel de depuración, consola).
   English is built into the program (src/lang_en.def); the others are files
   lang/xx.txt with "KEY = text" lines. Anything missing in a translation is
   shown in English. The texts of the game itself do not change. */
enum {
    TXT_NONE,                           /* 0: sin texto */
#define X(id, es) TXT_##id,
#include "lang_en.def"
#undef X
    TXT_COUNT
};

const char *tr(int id);

/* Idiomas disponibles: 0 is English; then the files found */
int lang_count(void);
const char *lang_code(int i);           /* "es", "en"... */
const char *lang_name(int i);           /* en su propio idioma: CASTELLANO, ENGLISH */
int lang_current(void);
int lang_select(const char *code);      /* 0 si ha ido bien; if not, English */
const char *lang_default(void);         /* por $LANGUAGE / $LC_ALL / $LC_MESSAGES / $LANG */
const char *lang_dir(void);             /* carpeta donde se buscan (o NULL) */

/* Nombre corto y descripción de una versión del juego, traducidos */
const char *tr_version_name(int idx);
const char *tr_version_desc(int idx);

#endif
