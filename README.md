# gng-recomp

Port nativo para Linux del arcade **Ghosts'n Goblins** (Capcom, 1985) mediante
recompilación estática del código 6809 a C, verificado contra MAME.

Este repositorio **no contiene ROMs ni nada derivado de ellas**. Cada usuario
aporta su propio `gng.zip` (set `gng` de MAME).

## Estructura

```
gng-recomp/
├── roms/      <- aquí va tu gng.zip (ignorado por git)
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
cp ~/ruta/a/gng.zip roms/
python3 tools/gng_rom.py roms/gng.zip
```

Extrae los gráficos:

```bash
python3 tools/extract_gfx.py roms/gng.zip out/
```

Comprueba que MAME arranca el juego con la misma ROM:

```bash
mame gng -rompath roms
```

## Hoja de ruta

- [x] Fase 0: estructura del proyecto, verificación de ROM, extracción de gráficos
- [ ] Fase 1: paleta real desde MAME y renderizado de pantallas (texto + fondo + sprites)
- [ ] Fase 2: desensamblado del 6809 y mapa de código/datos (con trazas de MAME)
- [ ] Fase 3: recompilador 6809 → C y verificación instrucción a instrucción
- [ ] Fase 4: sonido (Z80 + 2×YM2203) y frontend SDL2: jugable
- [ ] Fase 5: mejoras (panorámico, guardado, opciones...)
