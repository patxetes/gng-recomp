# gng-recomp: documentación técnica (desarrollo)

Port nativo para Linux del arcade **Ghosts'n Goblins** (Capcom, 1985) mediante
recompilación estática del código 6809 a C, verificado contra MAME.

Este repositorio **no contiene ROMs ni nada derivado de ellas**. Cada usuario
aporta su propio volcado original con los chips `gg1`…`gg17` (en MAME 0.289
ese set se llama **`gngb`**; el `gng` actual de MAME es una revisión posterior).

## Estructura

```
gng-recomp/
├── roms/      <- aquí van tus zip: gngb.zip y otras versiones (ignorado por git)
├── tools/     <- scripts Python: verificar ROM, extraer gráficos, recompilador...
├── mame/      <- scripts Lua para sacar trazas y datos de MAME
├── src/       <- el port en C
├── lang/      <- traducciones del menú y los avisos (en.txt...)
├── docs/      <- notas del hardware y del juego
└── out/       <- todo lo generado (ignorado por git)
```

Módulos del frontend (src/):

- `main_sdl.c`: ventana, bucle principal, teclas del port.
- `input.c`: controles de los dos jugadores (teclado y hasta dos mandos),
  asignación desde el menú, pulsos de moneda/empezar (4 frames sí, 3 no) y
  reparto a los puertos: recreativa de pie → todo al puerto P1 (turnos);
  cóctel (`dsw2 & 0x04`) → el jugador 2 a su puerto. Se guarda en `gng.cfg`
  como `control1_arriba = tecla:Up; mando:dpup`.
- `scores.c`: histórico de puntuaciones (`puntuaciones.txt`, una línea
  `versión;puntos;nivel;fecha;marcas;nombre`). La tabla del juego (BEST
  RANKING: 10 punteros en orden de puesto en $1518, o $1508 en gngprot,
  seguidos de 10 entradas de 7 bytes, BCD + 3 letras) no se toca: se
  localiza buscando los punteros y se copia al empezar la partida. Al acabar
  (`$02` deja de ser 2, ya pasadas las iniciales y la cuenta atrás de
  continuar) se leen los puntos de cada jugador (`$68`; el otro en +0x3E0) y,
  si entran en el top 10 de la versión, se apuntan en silencio con las
  iniciales de la entrada nueva de la tabla del juego que tenga esos puntos
  (o las últimas usadas). Cada línea lleva al final `;firma` (SipHash-2-4 de
  la línea con una clave fija en scores.c, 16 dígitos hex); las que no
  cuadran se ignoran. La primera línea es la cabecera "v2"; un fichero sin
  ella (de antes de las firmas) se firma entero una vez al cargarlo. Marcas T (trucos), R (procesador rápido), V
  (cambio de versión a mitad).
- `loading.c`: pantalla de carga; fondo opcional `<config>/pantalla_carga.png`
  leído con `png.c` (lector propio con inflate, sin dependencias), escalado
  por media de píxeles teniendo en cuenta que el píxel de la placa es 8:7.
- Datos de las versiones (`version_data_dir()` en version.c): `$GNG_DATA`,
  `$XDG_DATA_HOME/gng-recomp/data`, `~/.local/share/gng-recomp/data`,
  `<exe>/../share/gng-recomp/data`, `<exe>/data` (build/data). Idiomas:
  `<exe>/../share/gng-recomp/lang` o `lang/`. Instalación: `instalar.sh`
  (copia solo las versiones de build/versions.c) y `desinstalar.sh`.
- `crt.c`: efecto CRT en la CPU. Genera la imagen al tamaño de pantalla
  (alto múltiplo de 224) desde la de la placa: dos líneas vecinas como haces
  gaussianos cuyo grosor depende del brillo, interpolación horizontal
  afilada, resplandor (difuminado 5x3 en luz lineal), máscara de ranura y
  curvatura de barril con esquinas redondeadas. Lo fijo (origen de cada
  píxel, máscara, viñeteado) va en tablas que se rehacen al cambiar el
  tamaño; cada frame se reparte en hasta 8 hilos (pthreads).
- `menu.c`, `config.c`, `lang.c`, `video.c`, `sound.c`, `debug.c`, `transfer.c`.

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

## Jugar

```bash
make -j$(nproc)
./build/gng
```

| Acción | Teclado | Mando |
|---|---|---|
| Moneda | 5 | Select/Back |
| Empezar | 1 | Start |
| Mover | flechas | cruceta o stick |
| Disparar | Ctrl izq. o Z | X o B |
| Saltar | Alt izq. o X | A |
| Pausa / sonido / aspecto / reiniciar | P / M / F2 / F3 | |
| Menú de configuración | Tab | Botón central |
| Panel de depuración (con modo depuración) | F1 | |
| Vidas infinitas / tiempo congelado | L / T | |
| Cambiar de arma (en plena partida) | W | |
| Modo dios (enemigos y disparos no hacen daño) | G | |
| Nivel de la próxima partida | + / − (o RePág / AvPág) | |
| Guardar / cargar estado | F5 / F7 | |
| Formato 4:3 / 16:9 | F4 | |
| Pantalla completa / salir | F11 / Esc | |

Al encender (y al reiniciar) la placa pasa unos 6 segundos haciendo su test
de memoria con la pantalla en negro, igual que la recreativa. En ese rato se ve
una pantalla de carga (LOADING..., la versión y una barra de progreso, con la
fuente de la ROM). La misma pantalla sale al cambiar de versión en mitad de
una partida.

### Varias versiones del juego

Si en `roms/` hay más versiones además de `gngb.zip`, `make` las compila
todas en el mismo ejecutable y se eligen en el menú (Tab > VERSION, flechas
y Enter). Fuera de partida la placa arranca ya con la versión nueva. Ahora mismo hay catorce:
las cuatro mundiales (gngb, gng, gnga, gngc), la americana (gngt), cuatro
japonesas (makaimur, makaimurb, makaimurc, makaimurg), el prototipo (gngprot) y cuatro piratas
(gngbl, gngbla, gngblita, makaimurbbl). Ver `roms/README.md` y
`tools/versions.py`; para añadir otra,
`tools/find_version_data.py` localiza los datos que necesita.

La japonesa A (makaimur) tiene un interruptor de invencibilidad de fábrica:
aparece en Tab > Partida > INVENCIBLE solo con esa versión.

**Cambiar de versión sin perder la partida.** Si eliges otra versión en mitad
de una partida, el cambio queda pendiente («CAMBIARA AL MORIR O PASAR DE NIVEL»)
y se hace en el siguiente momento natural:

- cuando Arthur muere (siempre que le quede alguna vida), o
- cuando pasas de nivel sin morir.

En ese momento se guardan nivel, punto de control, vidas, puntuación, récord,
arma y las vidas extra ya ganadas por puntos. Se arranca la otra versión a toda
velocidad y en silencio («CAMBIANDO A ...»), se mete la moneda, se pulsa start,
se salta la intro y lo restaura todo. Sigues jugando en el mismo sitio.

- Si mueres en la última vida antes de que llegue el momento, o la partida es
  de dos jugadores, el cambio se hace al terminar la partida, como un arranque
  normal.
- Volver a elegir la versión actual cancela el cambio.
- «Reiniciar la placa» con un cambio pendiente arranca ya la versión elegida.

En el modo sin ventana: `./build/gng_headless ... --version makaimurg`.
Cada versión guarda su estado (F5/F7) en `out/estado_<versión>.sav`.

### Menú de configuración (Tab)

Menú principal con tres submenús y tres acciones siempre a mano:

- **Partida**: DIP switches de la placa (vidas, dificultad, vida extra,
  monedas, sonido en la demo, mueble, imagen girada, modo test) y el
  **modo depuración**.
- **Sonido**: volumen, silencio, salida y calidad.
  - SALIDA: MONO (un altavoz, como la placa), ESTEREO (por defecto) o ESTEREO
    AMPLIO. La placa tiene un solo altavoz; en estéreo se reparten sus 12 voces:
    la música va en las 6 voces FM (melodía y bajo al centro, el resto abiertas a
    los lados) y los efectos en el SSG (los de un chip algo a la izquierda y los
    del otro algo a la derecha). En MONO suena exactamente como antes.
  - CALIDAD: ALTA (por defecto) pasa de los 20,8 kHz del chip a 48 kHz con un
    filtro sinc de 16 coeficientes, que quita los agudos metálicos de la
    interpolación lineal (-42 dB por encima de 10,5 kHz frente a -24 dB).
    NORMAL es la interpolación lineal de siempre.
  - En el modo sin ventana: `--wav ... --salida 1 --hq` graba en estéreo.
- **Vídeo**: aspecto, scanlines y pantalla completa.
- DIP switches de fábrica, **procesador** (ORIGINAL: con los tiempos de la
  placa, incluidas sus ralentizaciones; RAPIDO: al doble de velocidad, sin
  ralentizaciones), **idioma**, reiniciar la placa, salir del juego.

### Formato 16:9 (Vídeo > FORMATO, o F4)

- **4:3**: como el monitor de la recreativa.
- **16:9**: 43 píxeles más de escenario a cada lado. El código del juego no se
  toca salvo un detalle (ver más abajo): solo se dibuja más de lo que ya hay.
  - Izquierda: lo que el juego ya dibujó y acaba de salir de pantalla.
  - Derecha: el juego dibuja cada columna nueva justo antes de que entre, así
    que lo que viene se lee del mapa del nivel en la ROM (bloques de 256x256 en
    el banco 2, metatiles de 32x32 en el banco 0 y tiles en el banco 1).
  - Cada frame se comprueba que lo leído del mapa coincide con lo que hay en
    pantalla. Si no (pantallas fijas como la del mapa al reaparecer, o el
    prototipo, que guarda el mapa de otra forma), los márgenes quedan en negro.
  - Los márgenes se cortan en los límites del nivel (el juego los guarda en
    $58-$5B) y los tiles animados (ventanas, fuegos) se ven con el mismo
    fotograma que en pantalla.
  - Sprites: la X del hardware tiene 9 bits y el juego la calcula módulo 512,
    así que lo que está a 256-299 píxeles también está en la lista de sprites
    (la placa lo dibuja fuera de pantalla). El port lo dibuja en el margen
    derecho: objetos, disparos y enemigos ya creados se ven llegar.
  - El juego solo mete en la lista de sprites lo que da por visible (rutina
    8e41: unos píxeles más allá del borde). En 16:9 un gancho del
    recompilador (id 3, en las 14 versiones) le dice que también es visible lo
    que está hasta 43 píxeles más allá de cada borde, así que objetos y
    enemigos se ven llegar por los márgenes. Puede cambiar algo la partida (lo
    que solo actúa cuando se ve empieza un poco antes); en 4:3 no se activa. `ampliado_como_la_placa = 1` en la configuración lo desactiva.
  - Los enemigos que nacen justo en el borde (a 256 píxeles) aparecen en el
    borde interior del margen derecho.

### Idiomas

El menú, los avisos, el panel de depuración, la pantalla de carga, los nombres
de las versiones y la ayuda de la consola están en castellano e inglés (Tab >
IDIOMA; cambia al momento y se guarda). La primera vez se elige el del sistema
(`$LANG`). Los textos del propio juego (marcador, GAME OVER...) no cambian.

- El castellano va dentro del programa (`src/lang_es.def`) y es la base: si a
  una traducción le falta algo, sale en castellano.
- Los demás idiomas son ficheros de texto en `lang/` (`lang/en.txt`), con
  líneas `CLAVE = TEXTO`. Para añadir otro basta copiar `en.txt` como `fr.txt`,
  traducirlo y elegirlo en el menú, sin recompilar.
- `python3 tools/check_lang.py` revisa los ficheros: claves que faltan o
  sobran, `%d`/`%s` que no coinciden y textos que no caben en pantalla.
- La fuente de la ROM solo tiene mayúsculas, números y unos pocos signos. Las
  tildes, la diéresis, la Ñ y la Ç se dibujan encima (o debajo) de la letra de
  la ROM; ¿ y ¡ son ? y ! girados.
- La carpeta `lang/` se busca junto al ejecutable (`build/../lang`) o en
  `$GNG_LANG_DIR`.

Con el menú abierto el juego se para. Flechas o cruceta para moverse,
Enter o A para entrar o cambiar, Esc o B para subir un nivel, Tab o el botón
central para cerrar. Todo se guarda en `~/.config/gng-recomp/gng.cfg`
(también F2, M y F11). Vidas, vida extra y dificultad se notan en la
siguiente partida.

**Modo depuración** (desactivado por defecto, como la máquina original): solo
con él activado funcionan F1, L, T, G, W, +/- y F5/F7. Al desactivarlo se
quitan los trucos que hubiera puestos.

Modo depuración: el selector de nivel actúa al terminar la intro de la princesa
de la siguiente partida que empieces. El estado se guarda en `out/estado.sav`.
Sin ventana: `./build/gng_headless --film 2000 25 out/film tests/partida.txt --nivel 3`.

Sonido: el Z80 de la placa de sonido se emula con un intérprete (`src/z80.c`) y
los dos YM2203 están escritos desde cero (`src/ym2203.c`). Para grabar el audio
sin ventana: `./build/gng_headless --wav 2200 out/partida.wav tests/partida.txt`.

Comparar con MAME jugando exactamente la misma partida:

```bash
mame gngb -rompath roms -plugins -noplugin data -nothrottle \
     -wavwrite out/mame_partida.wav -seconds_to_run 38 -autoboot_script mame/partida.lua
./build/gng_headless --wav 2200 out/partida.wav tests/partida.txt
python3 tools/compare_audio.py out/mame_partida.wav out/partida.wav out/comparacion.png
```

Comparar solo la placa de sonido (mismos comandos inyectados en los mismos frames
durante el test de RAM del arranque, sin depender de cómo vaya la partida):

```bash
GNG_SONIDOS=tests/sonidos_1.txt mame gngb -rompath roms -plugins -noplugin data -nothrottle \
     -wavwrite out/mame_sonidos_1.wav -seconds_to_run 18 -autoboot_script mame/sonidos.lua
./build/gng_headless --wav 1080 out/sonidos_1.wav --latch tests/sonidos_1.txt
python3 tools/compare_audio.py out/mame_sonidos_1.wav out/sonidos_1.wav out/comparacion_sonidos_1.png
```

## Fase 3: el juego recompilado

```bash
make -j$(nproc)                                       # genera build/gng_code_*.c y compila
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

Con un guion de pulsaciones (ver `tests/partida.txt`) se puede simular una partida:

```bash
./build/gng_headless --film 2200 4 out/play tests/partida.txt
```

- `tools/recomp.py`: traductor 6809 -> C (usa la traza si existe). Traduce además
  cualquier posible instrucción de toda la ROM (cobertura total), y reparte el
  código en 16 ficheros que se compilan en paralelo.
- `src/cpu.h`: registros y ALU del 6809 (flags exactos).
- `src/runtime.c`: la placa: memoria, bancos, entradas, vídeo, IRQ por frame.
- `build/`: código generado a partir de TU ROM (no se sube a git).

## Hoja de ruta

- [x] Fase 0: estructura del proyecto, verificación de ROM, extracción de gráficos
- [x] Fase 1: paleta real desde MAME y renderizado de pantallas (texto + fondo + sprites)
- [x] Fase 2: desensamblado del 6809 y mapa de código/datos (con trazas de MAME)
- [~] Fase 3: recompilador 6809 → C (hecho: el modo demo funciona) y verificación instrucción a instrucción (pendiente)
- [x] Frontend SDL2: jugable
- [x] Fase 4: sonido (Z80 + 2×YM2203), pendiente de comparar a oído con MAME
- [x] Fase 5a: modo depuración (panel, selector de nivel, trucos, guardar/cargar)
- [ ] Fase 5b: menú de DIP switches y volumen
- [ ] Fase 5: mejoras (panorámico, guardado, opciones...)

## Probar la compilación en otras distribuciones

`tools/probar_distros.sh [debian ubuntu fedora arch]` arranca un contenedor
desechable por distribución (podman o docker), instala solo los paquetes del
README y ejecuta dentro `tools/prueba_compilacion.sh`, que compila desde una
copia limpia (como un `git clone`: sin build/, out/ ni ROMs en el árbol),
comprueba que no hay avisos, pasa la prueba de RAM contra MAME (si existe
`out/ram_mame.bin`) y prueba `instalar.sh` / `desinstalar.sh`. El proyecto se
monta en solo lectura. Registros en `out/distros/<distro>.log`.

`tools/prueba_compilacion.sh` también vale solo, en el propio equipo, para
comprobar que una copia recién clonada compila.
