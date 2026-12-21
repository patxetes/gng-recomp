#ifndef GNG_ENGINE_H
#define GNG_ENGINE_H

#include <stdint.h>

/* The engine: the same port, but with nothing of the game inside. The version
   table comes from the player's data folder and the game code is compiled on
   their computer, with TinyCC as a library. Only built by 'make engine'. */

typedef void (*engine_code_t)(int32_t budget);

/* 1 if there is a complete version in this data folder */
int engine_has_data(const char *dir);

/* Fill gng_versions[] with the versions found in the data folder */
void engine_scan(const char *data_dir);

/* Game code of gng_versions[i], ready to run. The first time (or after an update
   that changes the code) it compiles it and saves the result; after that it just
   loads it. The code of the previous version stays valid until
   engine_release_previous(). Returns NULL if it cannot. */
engine_code_t engine_load(int i);
void engine_release_previous(void);

#endif
