# gng-recomp

Port nativo para Linux del arcade **Ghosts'n Goblins** (Capcom, 1985) mediante
recompilación estática del código 6809 a C, verificado contra MAME.

Este repositorio **no contiene ROMs ni nada derivado de ellas**. Cada usuario
aporta su propio volcado original con los chips `gg1`…`gg17` (en MAME 0.289
ese set se llama **`gngb`**; el `gng` actual de MAME es una revisión posterior).

## Estructura

```
gng-recomp/
├── roms/      <- aquí va tu gngb.zip (ignorado por git)
├── tools/     <- scripts Python: verificar ROM, extraer gráficos, recompilador...
├── mame/      <- scripts Lua para sacar trazas y datos de MAME
├── src/       <- el port en C (más adelante)
├── docs/      <- notas del hardware y del juego
└── out/       <- todo lo generado (ignorado por git)
```

## Puesta en marcha (EndeavourOS / Arch)

```bash
sudo pacman -S --needed git python python-numpy python-pillow gcc clang make mame
```

Coloca la ROM y comprueba que está bien:

```bash
cp ~/ruta/a/gngb.zip roms/
python3 tools/gng_rom.py roms/gngb.zip
```

Extrae los gráficos:

```bash
python3 tools/extract_gfx.py roms/gngb.zip out/
```

Comprueba que MAME arranca el juego con la misma ROM:

```bash
mame gngb -rompath roms
```

## Fase 1: capturar una pantalla en MAME y redibujarla

```bash
mame gngb -rompath roms -snapshot_directory snap -plugins -noplugin data \
     -autoboot_script mame/dump_frame.lua
# juega y pulsa Inicio (Home) en los momentos que quieras capturar
python3 tools/render_frame.py roms/gngb.zip out/frame_000.bin
```

Compara `out/frame_000_render.png` con la captura de MAME en `snap/gngb/`.
Si son iguales, nuestro "chip de vídeo" funciona.

## Fase 2: desensamblado del programa 6809

```bash
python3 tools/check_decoder.py roms/gngb.zip          # nuestro decodificador vs unidasm
tools/trace_mame.sh                                   # juega con traza (lento, es normal)
python3 tools/check_trace.py roms/gngb.zip out/trace_unique.log   # vs lo que ejecutó MAME
python3 tools/dis_main.py roms/gngb.zip out/dis out/trace_unique.log
```

El resultado está en `out/dis/`: `fijo.asm`, `banco_N.asm` y `resumen.txt`.
Las trazas se acumulan: cada sesión de `trace_mame.sh` suma código nuevo.

## Fase 3: el juego recompilado

```bash
make                                                  # genera build/gng_code.c y compila (tarda unos minutos)
./build/gng_headless 900 out/rec_900.bin 2100 out/rec_2100.bin
python3 tools/render_frame.py roms/gngb.zip out/rec_2100.bin
```

`gng_headless` ejecuta el juego recompilado sin pantalla ni sonido y guarda
capturas en los frames que le pidas, en el mismo formato que las de MAME.

Para verlo en movimiento (GIF a velocidad real):

```bash
mkdir -p out/film
./build/gng_headless --film 3600 4 out/film
python3 tools/film.py roms/gngb.zip out/film out/demo.gif
```

- `tools/recomp.py`: traductor 6809 -> C (usa la traza si existe).
- `src/cpu.h`: registros y ALU del 6809 (flags exactos).
- `src/runtime.c`: la placa: memoria, bancos, entradas, vídeo, IRQ por frame.
- `build/`: código generado a partir de TU ROM (no se sube a git).

## Hoja de ruta

- [x] Fase 0: estructura del proyecto, verificación de ROM, extracción de gráficos
- [x] Fase 1: paleta real desde MAME y renderizado de pantallas (texto + fondo + sprites)
- [x] Fase 2: desensamblado del 6809 y mapa de código/datos (con trazas de MAME)
- [~] Fase 3: recompilador 6809 → C (hecho: el modo demo funciona) y verificación instrucción a instrucción (pendiente)
- [ ] Fase 4: sonido (Z80 + 2×YM2203) y frontend SDL2: jugable
- [ ] Fase 5: mejoras (panorámico, guardado, opciones...)
