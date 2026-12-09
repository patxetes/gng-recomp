# Documentación de desarrollo

**[Read in English](DEVELOPMENT.md)** · [Volver al README](../README.es.md)

Cómo está hecho gng-recomp y cómo se verifica. Para la placa en sí (mapas de
memoria, variables de RAM, DIP switches, formato del mapa de los niveles), ver
las [notas del hardware](HARDWARE.es.md).

- [Principios](#principios)
- [Organización del código](#organización-del-código)
- [Proceso de compilación](#proceso-de-compilación)
- [El recompilador](#el-recompilador)
- [El runtime](#el-runtime)
- [El frontend](#el-frontend)
- [Verificación contra MAME](#verificación-contra-mame)
- [La versión sin ventana](#la-versión-sin-ventana)
- [Añadir una versión](#añadir-una-versión)
- [Idiomas](#idiomas)
- [Probar en otras distribuciones](#probar-en-otras-distribuciones)
- [Historia del proyecto](#historia-del-proyecto)

## Principios

- **El repositorio no contiene ROMs ni nada derivado de ellas.** Todo lo
  generado (código C, gráficos, datos) va a `build/` u `out/`, que git ignora.
  Cada usuario lo genera con sus propias ROMs.
- **La lógica del juego es el programa original.** El port reimplementa el
  hardware (vídeo, sonido, entradas) y recompila el código del 6809; nunca
  reimplementa el juego. Los extras se enganchan desde fuera.
- **Cada cambio se comprueba contra MAME.** La referencia es el set `gngb` de
  MAME 0.289; la versión sin ventana tiene que dar la misma RAM, frame a frame.

## Organización del código

```
gng-recomp/
├── roms/          tus zip (ignorado por git)
├── tools/         Python: identificación de ROMs, recompilador, gráficos, comparaciones
├── mame/          scripts Lua que sacan trazas, RAM y audio de MAME
├── src/           el port en C
├── lang/          traducciones (en.txt); el castellano va dentro (src/lang_es.def)
├── tests/         guiones de pulsaciones grabados (una partida, comandos de sonido)
├── docs/          documentación
├── build/         código, datos y ejecutables generados (ignorado por git)
└── out/           trazas, capturas, comparaciones (ignorado por git)
```

| Herramienta | Para qué sirve |
|---|---|
| `tools/build_versions.py` | La llama `make`: busca las versiones que hay en `roms/`, extrae sus datos y lanza el recompilador |
| `tools/versions.py` | Las 14 versiones: chips (por CRC), dirección del código en RAM, ganchos del recompilador, indicadores |
| `tools/recomp.py` | Recompilador estático 6809 → C |
| `tools/m6809.py`, `tools/dis_main.py` | Decodificador y desensamblador del 6809 |
| `tools/gng_rom.py` | Identificación y carga de ROMs (por CRC, sets split) |
| `tools/extract_gfx.py` | Decodifica letras, tiles y sprites |
| `tools/find_version_data.py` | Localiza los datos que necesita una versión nueva (código en RAM, direcciones de los ganchos) |
| `tools/render_frame.py`, `tools/film.py` | Dibujar una captura / un GIF animado |
| `tools/compare_ram_frames.py`, `compare_audio.py`, `compare_ciclos.py` | Comparaciones con MAME |
| `tools/check_decoder.py`, `check_trace.py`, `trace_mame.sh` | Comprobaciones del decodificador y de la cobertura con trazas de MAME |
| `tools/check_lang.py` | Revisa las traducciones (claves que faltan, formatos, longitud de los textos) |
| `tools/probar_distros.sh`, `prueba_compilacion.sh` | Pruebas de compilación en otras distribuciones |

## Proceso de compilación

```
make
 └─ build/versions.mk ← tools/build_versions.py roms [out/trace_unique.log]
      ├─ por cada versión encontrada en roms/ (chips reconocidos por CRC):
      │    build/data/<versión>/maincpu.bin, audiocpu.bin, gfx.bin
      ├─ por cada programa 6809 distinto:
      │    build/code_<programa>/<programa>_code_00..15.c + _dispatch.c
      └─ build/versions.c (tabla de versiones) y build/versions.mk (lista de objetos)
 └─ build/gng           frontend SDL2
 └─ build/gng_headless  sin ventana, para pruebas
```

- Las versiones que comparten programa comparten el código generado (14
  versiones, 10 programas).
- El script solo reescribe los ficheros cuyo contenido cambia, así que `make`
  recompila solo lo necesario.
- El C generado se compila con `-O0`: compila mucho más rápido y el juego sigue
  yendo cientos de veces más rápido de lo necesario.
- La traza de ejecución de MAME (`out/trace_unique.log`) es opcional. El
  recompilador cubre toda la ROM sin ella; un clon recién descargado genera un
  código idéntico.

## El recompilador

`tools/recomp.py` traduce a C el programa principal del 6809.

- **Cobertura total:** además del código al que se llega desde los puntos de
  entrada, se traduce cada byte de la ROM que podría empezar una instrucción
  válida, así que cualquier destino de salto existe en C. Los saltos indirectos
  pasan por una tabla de despacho (`_dispatch.c`).
- **Semántica exacta:** los registros y la ALU están en `src/cpu.h`, con los
  flags exactos (semiacarreo, desbordamiento, DAA...). Cada instrucción suma sus
  ciclos, así que las interrupciones y las ralentizaciones ocurren justo cuando
  ocurrían en la placa.
- **ROM por bancos:** la ventana 4000-5FFF tiene 5 páginas; cada página se
  traduce por separado y el registro de banco elige qué código se ejecuta.
- **Código en RAM:** al arrancar, el juego copia a la RAM una rutina de
  comprobación de la ROM y la ejecuta allí. Esa rutina se recompila desde su
  origen en la ROM y se asocia a su dirección en RAM (`ram_code` en
  `tools/versions.py`).
- **Código repartido** en 16 ficheros para compilarlos en paralelo.
- **Ganchos:** una versión puede pedir que se llame a `gng_hook(id)` en una
  dirección (`hooks` en `tools/versions.py`, implementados en `src/debug.c`).
  El gancho puede leer y cambiar registros y decidir si se ejecuta la
  instrucción original:

| Id | Nombre | Uso |
|---|---|---|
| 1 | `HOOK_GOD_ENEMY` | Modo dios: saltarse la rutina de colisión Arthur–enemigos |
| 2 | `HOOK_GOD_SHOT` | Modo dios: saltarse la rutina de colisión Arthur–disparos enemigos |
| 3 | `HOOK_WIDE_VISIBLE` | 16:9: dar por visibles los objetos hasta 43 px más allá de cada borde (rutina 8e41). Esa marca también la usan los choques y la lógica de los enemigos, así que en este modo la partida puede ir algo distinta que en la placa. Dibujarlos sin decírselo al juego se probó en 2026.12.08-5: el juego no anima ni mueve lo que está fuera de pantalla, y se veían quietos y parpadeando |

## El runtime

| Fichero | Contenido |
|---|---|
| `src/runtime.c` | La placa: mapa de memoria, bancos, entradas, DIP switches, búfer de sprites, una IRQ por frame |
| `src/video.c` | Letras, tiles y sprites con prioridades y paleta; márgenes del 16:9 desde el mapa del nivel |
| `src/sound.c`, `src/z80.c`, `src/ym2203.c` | Placa de sonido: intérprete del Z80 y dos YM2203 (FM + SSG) escritos desde cero, mezcla estéreo y remuestreo |
| `src/version.c` | Tabla de versiones y carga de los datos de cada una |
| `src/transfer.c` | Cambio de versión en plena partida: arranca la otra versión a toda velocidad por detrás y restaura el estado de la partida |
| `src/debug.c` | Modo depuración (panel, trucos, selector de nivel, estados guardados) y ganchos |
| `src/gamevars.h` | Nombres de las variables de RAM del juego |
| `src/platform.c` | Lo poco que cambia entre Linux y Windows: carpetas, listado de ficheros, hilos (sin SDL, así que también lo usa la versión sin ventana) |

**16:9.** El juego solo dibuja cada columna nueva del fondo justo antes de que
entre, así que el margen derecho se lee del mapa del nivel en la ROM (bloques de
256×256, metatiles de 32×32, tiles de 16×16; formato en
[HARDWARE.es.md](HARDWARE.es.md#mapa-de-los-niveles)). En cada frame se compara el
mapa decodificado con la RAM de vídeo, tolerando los tiles animados; si no
coinciden, los márgenes quedan en negro. Los sprites de los márgenes salen de la
X de 9 bits de los sprites. El gancho 3 hace que el juego mantenga visibles los
objetos un poco más lejos. `ampliado_como_la_placa = 1` desactiva el gancho.

## El frontend

| Fichero | Contenido |
|---|---|
| `src/main_sdl.c` | Ventana, bucle principal, teclas del port, presentación |
| `src/input.c` | Controles de los dos jugadores (teclado y hasta dos mandos), asignación, pulsos de moneda/empezar (4 frames pulsado y 3 suelto, como espera la rutina del monedero), reparto a los puertos de la placa: de pie → todo al P1 (turnos); mesa (`dsw2 & 0x04`) → el jugador 2 a su puerto. Cada tecla va a una sola acción |
| `src/menu.c`, `src/config.c` | Menú de configuración y `~/.config/gng-recomp/gng.cfg` |
| `src/lang.c` | Traducciones |
| `src/scores.c` | Histórico de puntuaciones (ver más abajo) |
| `src/loading.c`, `src/png.c` | Pantalla de carga; fondo PNG opcional leído con un decodificador propio (inflate propio, sin dependencias) |
| `src/crt.c` | Efecto CRT en la CPU (ver más abajo) |
| `src/port_version.h` | Versión del port y notas de la entrega, que se imprimen al arrancar |

**Puntuaciones.** La tabla BEST RANKING del juego no se toca nunca. En el game
over, el subestado `$05` pasa por 2 (entrada nueva en la tabla del juego), 3
(iniciales) y 4 (pantalla de continuar). Al llegar a 4 las iniciales ya son
definitivas, así que ahí se apuntan los puntos del jugador en curso (`$68`),
aunque luego se salga del juego o se reinicie durante la cuenta atrás. Cuando el
juego sale del modo partida (`$02` deja de ser 2) se añade lo que falte, como el
jugador que esperaba en una partida a dos (su bloque está en +0x3E0). Si entran en el top 10 de la versión, se añaden a
`puntuaciones.txt` con las iniciales de la entrada nueva de la tabla del juego
(o las últimas usadas). Cada línea acaba con una firma SipHash-2-4 (clave fija en
`scores.c`); las que no cuadran se ignoran.

**CRT.** `crt.c` genera la imagen al tamaño exacto del área de juego (el mismo
que sin efectos, hasta 1344 líneas; por encima la escala la tarjeta) a partir de
la de la placa: cada línea es un haz gaussiano cuyo grosor depende de
su brillo, interpolación horizontal afilada, resplandor (difuminado de 5×3 en luz
lineal), máscara de ranura y curvatura de barril con esquinas redondeadas. Todo
lo fijo (origen de cada píxel, máscara, viñeteado) va en tablas que solo se
rehacen al cambiar el tamaño o los ajustes; cada frame se reparte en hasta 8
hilos.

**Instalación.** `instalar.sh` copia el ejecutable, los datos de las versiones
de `build/versions.c` y las traducciones, añade una entrada de escritorio y un
icono (`tools/gng-recomp.svg`) y escribe `desinstalar.sh`. El juego busca sus
datos en `$GNG_DATA`, `$XDG_DATA_HOME/gng-recomp/data`,
`~/.local/share/gng-recomp/data`, `<exe>/../share/gng-recomp/data` y
`<exe>/data`.

## Verificación contra MAME

Los scripts Lua de `mame/` juegan en MAME la misma partida grabada
(`tests/partida.txt`: moneda, start y joystick en frames fijos) y vuelcan lo que
hace falta para comparar.

**RAM, frame a frame** (la prueba principal):

```bash
mame gngb -rompath roms -plugins -noplugin data -nothrottle -sound none \
     -seconds_to_run 25 -autoboot_script mame/ram_frames.lua      # → out/ram_mame.bin
./build/gng_headless --ramframes 1289 1309 out/ram_port.bin tests/partida.txt
python3 tools/compare_ram_frames.py out/ram_mame.bin out/ram_port.bin
```

Todos los frames tienen que salir «igual». Esta prueba se pasa antes de cada
entrega.

**Vídeo:** `mame/dump_frame.lua` captura frames en MAME; `tools/render_frame.py`
dibuja la misma memoria con el código de vídeo del port; las dos imágenes tienen
que coincidir píxel a píxel (salvo los sprites en movimiento, que van con un
frame de retraso).

**Audio:**

```bash
mame gngb -rompath roms -plugins -noplugin data -nothrottle \
     -wavwrite out/mame_partida.wav -seconds_to_run 38 -autoboot_script mame/partida.lua
./build/gng_headless --wav 2200 out/partida.wav tests/partida.txt
python3 tools/compare_audio.py out/mame_partida.wav out/partida.wav out/comparacion.png
```

`mame/sonidos.lua` con `tests/sonidos_*.txt` inyecta comandos de sonido durante
el test de RAM del arranque, para comparar la placa de sonido sola.

**Decodificador y ciclos:** `tools/trace_mame.sh` registra las instrucciones que
ejecuta MAME; `tools/check_trace.py` y `tools/check_decoder.py` comparan con ellas
nuestro decodificador, y `mame/ciclos.lua` + `tools/compare_ciclos.py` comparan
los ciclos.

## La versión sin ventana

`build/gng_headless` ejecuta el juego sin ventana ni dispositivo de sonido.

| Opción | Uso |
|---|---|
| `--ramframes A B fichero` | Volcar la RAM entre dos frames (para comparar con MAME) |
| `--anchoppm A B dir [guion]` | Guardar la imagen 16:9 (PPM) de cada frame entre A y B |
| (reproductor) | Mientras se ve una grabación, `src/replay.c` guarda una foto completa cada `PLAY_KEY` (60) frames; `play_seek` va a cualquier frame, recalculando un tramo de 60 desde su foto para ir hacia atrás. Saltar da la misma RAM que verla de corrido |
| (ficha y exportación) | Las grabaciones `GNGINP02` llevan tras la cabecera de 56 bytes una ficha de 512 bytes de texto `clave=valor` (fecha, filtros al empezar y, al terminar, `frames`, `trucos`, `procesador_rapido`, `nivel_max`, `puntos`); las `GNGINP01`, sin ficha, se siguen leyendo. `src/export.c` (sin SDL) exporta en dos pasadas: primero el sonido a un WAV temporal y después las imágenes en crudo a ffmpeg por una tubería (`libx264 -preset veryfast -crf 22`, AAC; `GNG_X264` sustituye las opciones de vídeo, p. ej. `GNG_X264="-c:v libx264 -preset slow -crf 20"`); sin ffmpeg, PNG + WAV |
| `--exportar GRABACIÓN SALIDA [--sin-filtros]` | Exportar a vídeo sin ventana. Sin ficha, los filtros salen de `GNG_EXPORT_LOOK="16:9,aspecto43,scanlines,crt,curvatura"`; `GNG_REC_META` cambia la ficha de las grabaciones de prueba |
| `--grabar FICHERO` / `--reproducir FICHERO` | Grabar la ejecución en un `.gnginp` / reproducir uno (en cualquier modo; los frames siguen la numeración de la grabación). Con `GNG_RECF=N` dice qué frame de la placa es el frame N de la grabación (el contador **F** de la pantalla) |
| `--film frames paso carpeta` | Guardar frames para `tools/film.py` |
| `--wav frames fichero` | Grabar el audio (`--salida 1` estéreo, `--hq` alta calidad) |
| `--latch fichero` | Inyectar comandos de sonido en vez de jugar |
| `--version id` | Elegir la versión (p. ej. `makaimurg`) |
| `--nivel n`, `--arma n`, `--dios` | Modo depuración: nivel inicial, arma, modo dios |
| `--dsw XXYY` | DIP switches en hexadecimal: DSW1 = XX, DSW2 = YY |
| `--ciclos frames fichero`, `--render captura png` | Estado de la CPU por frame para `tools/compare_ciclos.py`; dibujar una captura con el código de vídeo del port |

Como último argumento se puede dar un guion (como `tests/partida.txt`) para
reproducir pulsaciones grabadas.

## Añadir una versión

1. Mirar qué chips cambian respecto a gngb (CRC, parecido).
2. `python3 tools/find_version_data.py gg4 gg3 gg5` encuentra `ram_code` y las
   direcciones de los ganchos. Sin código en RAM: `ram_code="ninguno"`.
3. Añadir la entrada en `tools/versions.py` y sus nombres en `lang/*.txt`; `make`
   solo compila lo nuevo.

## Idiomas

- El castellano va dentro del programa (`src/lang_es.def`) y es la base: lo que
  le falte a una traducción sale en castellano.
- Los demás idiomas son ficheros de texto en `lang/` con líneas `CLAVE = TEXTO`.
  Copiar `en.txt` como, por ejemplo, `fr.txt` y traducirlo añade un idioma sin
  recompilar.
- `python3 tools/check_lang.py` avisa de claves que faltan o sobran, `%d`/`%s`
  que no coinciden y textos que no caben en pantalla.
- La fuente de la ROM solo tiene mayúsculas, números y unos pocos signos. Las
  tildes, la diéresis, la Ñ y la Ç se dibujan encima (o debajo) de la letra de la
  ROM; ¿ y ¡ son ? y ! girados; la flecha abajo es la flecha arriba de la ROM
  girada.
- Cirílico (`src/cyr_font.h`, lo usa `lang/ru.txt`): las letras iguales a una
  latina (А, В, Е, К, М...) usan esa letra de la ROM; И y Я son la N y la R de
  la ROM dadas la vuelta; el resto las dibuja el port con el mismo estilo de
  trazos de 2 píxeles. Hay también versión para la fuente propia del port y
  para la fuente pequeña del panel.

## Windows

- `src/platform.c` reúne todo lo que cambia (carpetas, listado de ficheros,
  hilos); lo demás es C portable y SDL2.
- **En Windows**, con MSYS2 (terminal MINGW64), `make` compila `build/gng.exe`,
  le mete el icono (`src/gng.rc`, `tools/gng-recomp.ico`) y copia `SDL2.dll`.
- **Desde Linux**, con mingw-w64 (`sudo pacman -S mingw-w64-gcc wine`) y el
  paquete `SDL2-devel-2.x-mingw` de las versiones publicadas de SDL:
  `make win SDL2_MINGW=/ruta/x86_64-w64-mingw32` compila `build/win/gng.exe`
  (objetos en `build/win/`, para no mezclarse con los de Linux) y copia
  `SDL2.dll`. Se prueba desde la raíz del proyecto con `wine build/win/gng.exe`.
  `CONSOLE=1` deja la ventana de consola para ver los mensajes.
- `instalar.bat` / `instalar.ps1` instalan por usuario (sin administrador) en
  `%LOCALAPPDATA%\Programs\gng-recomp`, con accesos directos en el menú Inicio
  y una entrada en Aplicaciones instaladas (`HKCU\...\Uninstall\gng-recomp`).

## Probar en otras distribuciones

`tools/probar_distros.sh [debian ubuntu fedora arch]` arranca un contenedor
desechable por distribución (podman o docker), instala solo los paquetes de la
guía de instalación y ejecuta dentro `tools/prueba_compilacion.sh`. Ese script
compila desde una copia limpia (como un `git clone`: sin `build/`, `out/` ni ROMs
en el árbol), comprueba que no hay avisos del compilador, pasa la prueba de RAM
contra MAME (si existe `out/ram_mame.bin`) y prueba `instalar.sh` y
`desinstalar.sh`. El proyecto se monta en solo lectura. Los registros van a
`out/distros/<distro>.log`.

`tools/prueba_compilacion.sh` también vale solo, para comprobar que un clon
recién descargado compila en tu equipo.

## Historia del proyecto

| Fase | Resultado |
|---|---|
| 0-1 | Identificación de la ROM, extracción de gráficos, paleta desde MAME, renderizador validado píxel a píxel |
| 2 | Decodificador y desensamblador del 6809, comprobados con trazas de MAME |
| 3 | Recompilador con cobertura total de la ROM; el juego funciona |
| 4 | Placa de sonido (Z80 + 2 × YM2203), calibrada contra MAME |
| 5 | Modo depuración, menú de configuración |
| 6 | 14 versiones en un solo ejecutable |
| 7 | 6809 con ciclos exactos: RAM idéntica a MAME frame a frame |
| 8-11 | Cambio de versión en plena partida, pantalla de carga, estéreo, idiomas |
| 12 | Modo 16:9 |
| 13-16 | Controles, puntuaciones, instalador, efectos CRT |
