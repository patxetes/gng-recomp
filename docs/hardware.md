# Hardware de Ghosts'n Goblins (Capcom, 1985)

Notas de referencia para el port. Fuente principal: el driver de MAME
`src/mame/capcom/gng.cpp`. Lo marcado con ⚠ está escrito de memoria y hay que
confirmarlo leyendo ese fichero antes de dar nada por bueno.

## Placa

| Componente      | Detalle                                   |
|-----------------|-------------------------------------------|
| CPU principal   | Motorola 6809 a 1,5 MHz                   |
| CPU de sonido   | Zilog Z80 a 3 MHz                         |
| Sonido          | 2 × Yamaha YM2203 (FM + SSG)              |
| Pantalla        | 256×224 visibles, horizontal, ~60 Hz      |

## Gráficos (confirmado: el extractor los decodifica bien)

| Capa      | ROMs           | Tamaño | Bits/píxel | Cantidad | Transparente |
|-----------|----------------|--------|------------|----------|--------------|
| Texto     | gg1            | 8×8    | 2          | 1024     | color 3      |
| Fondo     | gg6–gg11       | 16×16  | 3          | 1024     | (opaco*)     |
| Sprites   | gg12–gg17      | 16×16  | 4          | 1024 (768 usados) | color 15 |

\* Tiles del fondo con el bit 3 del atributo: sus colores 0 y 6 quedan detrás
de los sprites y el resto por delante (confirmado con capturas).

La **paleta no está en ROM**: la CPU la escribe en RAM. 256 colores de 12 bits:
byte en 0x3800+i = RRRRGGGG, byte en 0x3900+i = BBBBxxxx (confirmado con el código
recompilado; MAME llama "palette" a la mitad de 0x3900 y "palette_ext" a la de 0x3800).

Los **sprites van con un frame de retraso**: en cada vblank la placa copia
0x1e00-0x1fff a un búfer y dibuja desde él.

El render de `tools/render_frame.py` coincide con MAME en todos los píxeles
salvo los sprites en movimiento (por ese frame de retraso).

## Mapa de memoria de la CPU principal (6809) ⚠

| Dirección     | Uso                                              |
|---------------|--------------------------------------------------|
| 0000-1dff     | RAM de trabajo                                   |
| 1e00-1fff     | RAM de sprites                                   |
| 2000-27ff     | RAM de vídeo de la capa de texto                 |
| 2800-2fff     | RAM de vídeo del fondo                           |
| 3000-3004     | Entradas: sistema, jugador 1, jugador 2, DIP 1, DIP 2 |
| 3800-39ff     | Paleta                                           |
| 3a00          | Comando para la CPU de sonido                    |
| 3b08-3b0b     | Scroll X/Y del fondo                             |
| 3c00          | Watchdog / nada                                  |
| 3d00-3d07     | Flip de pantalla, contadores de monedas          |
| 3e00          | Selector de banco                                |
| 4000-5fff     | Ventana de banco (8 KB): gg5 páginas 0-3, o gg4  |
| 6000-7fff     | ROM fija (segunda mitad de gg4)                  |
| 8000-ffff     | ROM fija (gg3), con los vectores de interrupción al final |

## Mapa de memoria de la CPU de sonido (Z80) ⚠

| Dirección     | Uso                       |
|---------------|---------------------------|
| 0000-7fff     | ROM (gg2)                 |
| c000-c7ff     | RAM                       |
| c800          | Comando recibido del 6809 |
| e000-e001     | YM2203 #1                 |
| e002-e003     | YM2203 #2                 |

## Programa principal (hallazgos del desensamblado)

- RESET -> 6000. Inicializa sprites, VRAM y scroll, pone el banco 3 y salta a 54ff.
- IRQ -> 65c4, una vez por frame: watchdog, contador de frames en $20, cambio de
  banco y despacho por una tabla de saltos según el estado del juego ($02).
- El resto de vectores (FIRQ, NMI, SWI) no se usan (apuntan a ffff).
- El juego escribe en 3e00 los valores 0 a 4: confirma las 5 páginas de banco.
- Usa muchísimo las tablas de saltos (`ldu #tabla` + `jmp [b,u]`); la tabla suele
  ir justo antes de la primera rutina a la que apunta.
- Las animaciones son "guiones" de datos que se pasan en U (`ldu #datos` + `jmp rutina`).
- Al arrancar, el juego copia una rutina de comprobación de ROM (checksum) desde
  55d1 (banco 3) a la RAM en 1a00 y la ejecuta allí. Es el único código que corre
  desde RAM: el recompilador tendrá que tratarlo aparte.
- Nuestro decodificador coincide con MAME en las 8.106 instrucciones distintas
  ejecutadas en la primera traza (demo + partida).
