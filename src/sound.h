#ifndef GNG_SOUND_H
#define GNG_SOUND_H

#include <stdint.h>

#define SOUND_RATE 48000                 /* frecuencia de salida */
#define Z80_CYCLES_PER_FRAME 50304       /* Z80 a 3 MHz: el doble que el 6809 */

void sound_init(const uint8_t *audiocpu_rom);
void sound_irq(void);                    /* IRQ periódica del Z80 (4 por frame) */
void sound_run(int z80_cycles);          /* ejecuta el Z80 y genera muestras */

/* Entrega las muestras pendientes, ya remuestreadas a SOUND_RATE, en estéreo
   intercalado (L R L R...). Devuelve cuántos pares ha escrito (como mucho
   'max', así que 'out' debe tener sitio para 2*max valores). */
int sound_fetch(int16_t *out, int max);

/* Salida: mode 0 mono (como la placa), 1 estéreo, 2 estéreo amplio;
   hq 1 = remuestreo con filtro sinc, 0 = interpolación lineal */
void sound_set_output(int mode, int hq);

/* Estado completo de la placa de sonido (para guardar/cargar partida) */
#define SOUND_STATE_SIZE 16384
void sound_save(uint8_t *buf);
int sound_state_valid(const uint8_t *buf);     /* 0 si el estado está dañado */
void sound_load(const uint8_t *buf);

#endif
