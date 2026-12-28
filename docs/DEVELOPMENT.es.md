<div align="center">

# 🛠️ Documentación de desarrollo

**Cómo está hecho gng-recomp y cómo se comprueba contra MAME**

<sub>[🏠 README](../README.es.md) · [🚀 Instalación](INSTALL.es.md) · [🎮 Manual](MANUAL.es.md) · [💾 ROMs](../roms/README.es.md) · **🛠️ Desarrollo** · [🔌 Hardware](HARDWARE.es.md) · [Read in English](DEVELOPMENT.md)</sub>

</div>

> [!NOTE]
> **Para jugar no hace falta nada de esto.** Es la documentación interna: cómo se recompila el
> juego, cómo está organizado el código y cómo se verifica. Para la placa en sí (mapas de memoria,
> variables de RAM, DIP switches, formato de los mapas) ver las [notas del hardware](HARDWARE.es.md).

- [🧭 Principios](#principios)
- [🗂️ Organización del código](#organizacion-del-codigo)
- [🏗️ Proceso de compilación](#proceso-de-compilacion)
- [🔁 El recompilador](#el-recompilador)
- [🧩 El runtime](#el-runtime)
- [🖥️ El frontend](#el-frontend)
- [✅ Verificación contra MAME](#verificacion-contra-mame)
- [🤖 La versión sin ventana](#la-version-sin-ventana)
- [➕ Añadir una versión](#anadir-una-version)
- [🌍 Idiomas](#idiomas)
- [🪟 Windows](#windows)
- [🐧 Probar en otras distribuciones](#probar-en-otras-distribuciones)
- [📜 Historia del proyecto](#historia-del-proyecto)

<a id="principios"></a>
## 🧭 Principios

| Principio | Qué significa en la práctica |
|---|---|
| 🚫 **Nada de las ROMs en el repositorio** | Todo lo generado (código C, gráficos, datos) va a `build/` u `out/`, que git ignora. Cada cual lo genera con sus propias ROMs |
| 🎯 **La lógica es el programa original** | El port reimplementa el hardware (vídeo, sonido, entradas) y recompila el código del 6809; nunca reimplementa el juego. Los extras se enganchan desde fuera |
| ✅ **Todo se comprueba contra MAME** | La referencia es el set `gngb` de MAME 0.289; la versión sin ventana tiene que dar la misma RAM, frame a frame |
| 💬 **Comentarios del código en inglés** | El código nuevo se comenta en inglés. En los ficheros antiguos aún hay comentarios en castellano |

<a id="organizacion-del-codigo"></a>
## 🗂️ Organización del código

| Carpeta | Contenido |
|---|---|
| `roms/` | Tus zip (ignorado por git) |
| `tools/` | Python: identificación de ROMs, recompilador, gráficos, comparaciones |
| `mame/` | Scripts Lua que sacan trazas, RAM y audio de MAME |
| `src/` | El port en C |
| `src/engine/` | El [motor sin el juego](#motor) |
| `src/prepare/` | Identificación de ROMs, recompilador y gráficos, en C (ver [Proceso de compilación](#proceso-de-compilacion)) |
| `packaging/` | Lo que va en los paquetes del motor: `pack.sh`, `recomplauncher.json`, textos y licencias |
| `third_party/lzma/` | Descompresor de 7z del [LZMA SDK](https://www.7-zip.org/sdk.html), sin cambios (dominio público) |
| `third_party/recomp-achievements/` | Biblioteca que le cuenta los [logros](#logros) a Recomp Launcher, sin cambios |
| `lang/` | Traducciones (`es.txt`, `ru.txt`); el inglés va dentro (`src/lang_en.def`) |
| `tests/` | Guiones de pulsaciones grabados (una partida, comandos de sonido) la prueba del motor sin ROMs y las pruebas de los logros |
| `docs/` | Documentación |
| `build/` | Código, datos y ejecutables generados (ignorado por git) |
| `out/` | Trazas, capturas, comparaciones (ignorado por git) |

| Herramienta | Para qué sirve |
|---|---|
| `tools/build_versions.py` | La llama `make`: busca las versiones que hay en `roms/`, extrae sus datos y lanza el recompilador |
| `tools/versions.py` | Las 14 versiones: chips (por CRC), dirección del código en RAM, ganchos del recompilador, indicadores |
| `tools/recomp.py` | Recompilador estático 6809 → C |
| `tools/check_prepare.py` | Comprueba que `src/prepare/` y las herramientas en Python dan lo mismo (`make check-prepare`) |
| `tools/m6809.py`, `tools/dis_main.py` | Decodificador y desensamblador del 6809 |
| `tools/gng_rom.py` | Identificación y carga de ROMs (por CRC, sets split) |
| `tools/extract_gfx.py` | Decodifica letras, tiles y sprites |
| `tools/find_version_data.py` | Localiza los datos que necesita una versión nueva (código en RAM, direcciones de los ganchos) |
| `tools/render_frame.py`, `tools/film.py` | Dibujar una captura / un GIF animado |
| `tools/compare_ram_frames.py`, `compare_audio.py`, `compare_ciclos.py` | Comparaciones con MAME (`compare_ram_frames.py --resumen` para la prueba larga) |
| `tools/check_decoder.py`, `check_trace.py`, `trace_mame.sh` | Comprobaciones del decodificador y de la cobertura con trazas de MAME |
| `tools/check_launcher.py` | Comprueba `recomplauncher.json` con los ajustes del port |
| `tools/check_lang.py` | Revisa las traducciones (claves que faltan, formatos, longitud de los textos) |
| `tools/probar_distros.sh`, `prueba_compilacion.sh` | Pruebas de compilación en otras distribuciones |

<a id="proceso-de-compilacion"></a>
## 🏗️ Proceso de compilación

```mermaid
flowchart TD
    M["make"] --> BV["tools/build_versions.py roms<br/>(+ out/trace_unique.log opcional)"]
    BV -->|cada versión encontrada| D["build/data/&lt;versión&gt;/<br/>maincpu.bin, audiocpu.bin, gfx.bin"]
    BV -->|cada programa 6809 distinto| C["build/code_&lt;programa&gt;/<br/>_code_00..15.c + _dispatch.c"]
    BV --> T["build/versions.c (tabla)<br/>build/versions.mk (objetos)"]
    C --> G["build/gng<br/>frontend SDL2"]
    C --> H["build/gng_headless<br/>sin ventana, para pruebas"]
    T --> G
    T --> H
```

- Las versiones que comparten programa comparten el código generado (14 versiones, 10 programas).
- El script solo reescribe los ficheros cuyo contenido cambia, así que `make` recompila solo lo
  necesario.
- El C generado se compila con `-O0`: compila mucho más rápido y el juego sigue yendo decenas de veces
  más rápido de lo necesario (unas 50 en una máquina virtual con dos núcleos).
- La traza de ejecución de MAME (`out/trace_unique.log`) es opcional. El recompilador cubre toda la
  ROM sin ella; un clon recién descargado genera un código idéntico.
- El C generado también compila con [TinyCC](https://github.com/TinyCC/tinycc) (probado en Linux
  x86-64, y en arm64 con QEMU) y da la misma RAM. `make` sigue usando el compilador del sistema.
- `src/prepare/` hace lo mismo que `build_versions.py` en C, sin Python ni otras bibliotecas:
  `make build/gng_prepare` y `./build/gng_prepare CARPETA roms`. `make` sigue usando las
  herramientas en Python.
- `src/prepare/` lee **zip** (`zip.c`, propio) y **7z** (`sevenzip.c`, con el LZMA SDK); `archive.c` los
  distingue por su contenido. Las herramientas en Python solo leen zip, porque Python no abre 7z sin
  paquetes adicionales.

> [!IMPORTANT]
> El recompilador y la tabla de versiones están dos veces, en Python y en C. Si cambias uno, cambia el
> otro y ejecuta `make check-prepare`: compara byte a byte todos los ficheros generados.

<a id="motor"></a>
### ⚙️ El motor sin el juego

El ejecutable normal lleva dentro el juego traducido, así que no se puede compartir. `make engine`
crea el mismo port **sin nada del juego dentro**: usa [TinyCC](https://github.com/TinyCC/tinycc) como
biblioteca para compilar el código del juego en el equipo de quien juega. GitHub Actions
[hace sus paquetes](#paquetes-automaticos) para Linux y Windows.

```bash
make engine                          # la primera vez descarga TinyCC (necesita git)
./build/engine/gng --prepare roms    # solo la primera vez: prepara tus ROMs
./build/engine/gng
```

Hay dos formas de darle las ROMs:

- **La carpeta `roms` junto al programa.** Deja ahí tus zip o 7z y abre el juego: prepara lo que sea
  nuevo. Si todavía no hay juego, crea la carpeta y lo avisa en pantalla.
- **`gng --prepare`**, sin ventana y sin preguntar nada. Es la que sirve para lanzadores y scripts.

| `gng --prepare` | |
|---|---|
| `RUTA...` | Ficheros zip o 7z, o carpetas con ellos. Sin ninguna, solo compila lo que ya esté preparado |
| `--input=ID:RUTA` | Lo mismo, con un nombre para decir qué fichero no vale |
| `--data=CARPETA` | Dónde dejar el resultado. Si no se indica: `$GNG_DATA`, `$RECOMPLAUNCHER_DATA/data`, la carpeta del programa con `portable.txt`, o la que ya tenga datos |
| `--version=SET` | Versión que se compila (`gngb`, `makaimurg`...). Si no se indica, la de la configuración |

Termina con 0 solo si el juego está listo, y entonces deja `prepared.txt` en la carpeta de datos.

```mermaid
flowchart TD
    S["Versión elegida"] --> K{"¿Código guardado<br/>y al día?"}
    K -->|sí| L["Cargarlo"]
    K -->|no| R["Traducir maincpu.bin a C,<br/>en memoria"]
    R --> T["Compilar con TinyCC"]
    T --> F["Guardar en data/code/"]
    F --> L
    L --> P["Jugar"]
```

- El código de cada versión se compila **una sola vez**, la primera vez que se usa. Solo se vuelve a
  compilar si una actualización cambia el recompilador, `cpu.h`, `runtime.h` o la revisión de TinyCC.
- Las ROMs solo hacen falta para preparar los datos; después se pueden borrar.
  Sus chips se guardan en `data/chips` (por CRC), para que un set parcial añadido más tarde encuentre los
  de su padre.
- Cada programa ocupa unos 46 MB en disco (68 MB en arm64).
- Un fichero guardado solo se usa si está entero y su nombre lleva la clave correcta (una suma de todo
  lo anterior y del propio programa). Si no, se vuelve a hacer.
- Si la carpeta de datos no se puede escribir, el código se guarda en la del usuario; si tampoco, se
  compila solo para esa sesión.
- `src/engine/engine.c` lleva la tabla de versiones y el código guardado, y `src/engine/setup.c`, la
  preparación. Todo lo demás es común con la compilación normal.

**Comprobado contra la compilación normal:** la misma RAM en todas las versiones (12.000 frames de
juego al azar), y la misma RAM, imagen y sonido tras 24 cambios de versión seguidos. Contra MAME, la
[prueba de RAM](#verificacion-contra-mame) pasa también en arm64 (QEMU) y Windows (Wine).

**Detalles que conviene saber al portarlo:**

| Sistema | Detalle |
|---|---|
| 🐧 **Linux con SELinux** | No se puede ejecutar código desde el heap, y TinyCC pide su memoria con `malloc`. `engine_scan()` fija `M_MMAP_THRESHOLD` para que los bloques grandes vayan siempre aparte |
| 🪟 **Windows** | El código generado solo llega a las variables del motor si se declaran `__declspec(dllimport)`; lo añade `engine.c` |
| 🍎 **macOS** | TinyCC lo admite (Intel y Apple Silicon), pero el motor no se ha probado ahí |

**Compilación cruzada, por ejemplo para arm64.** TinyCC se compila como un solo fichero con los ajustes
de `src/engine/tcc/config.h`, así que no hace falta su `configure`. `HOSTCC` es el compilador de tu
equipo y `OBJ`, una carpeta aparte:

```bash
make OBJ=build/arm64 CC=aarch64-linux-gnu-gcc HOSTCC=gcc \
     SDL_CFLAGS="-I<SDL2 para arm64>/include/SDL2" SDL_LIBS="-L<SDL2 para arm64>/lib -lSDL2" \
     build/arm64/engine/gng
```

Para que funcione en sistemas más antiguos, compila con las bibliotecas de una distribución antigua (el
paquete usa las de Ubuntu 22.04). En un paquete, SDL2 va en `lib/`, con `-Wl,-rpath,'$$ORIGIN/lib'` en
`SDL_LIBS`.

**Hacer los paquetes a mano.** Son los scripts que usa GitHub Actions. Cada uno descarga su SDL2 (versión y
sumas en `packaging/sdl2.sh`), compila el motor y deja el paquete en `build/packages/`:

```bash
packaging/build-linux.sh      # para el procesador de este equipo; mejor dentro de Ubuntu 22.04
packaging/build-windows.sh    # desde Linux, con mingw-w64
```

`packaging/pack.sh` es el último paso suelto: junta el motor, SDL2, los idiomas, las licencias,
`portable.txt` y `recomplauncher.json`.

<a id="paquetes-automaticos"></a>
### 📦 Paquetes automáticos

`.github/workflows/packages.yml` hace los paquetes en GitHub:

```mermaid
flowchart TD
    P["Push a main"] --> C["Comprobaciones"]
    T["Push de una etiqueta, v2026.12.22-3"] --> C
    C --> L["Linux x64 y ARM64"]
    C --> W["Windows x64"]
    W --> R["Prueba en un Windows real"]
    L --> A["Paquetes en la ejecución, en Artifacts"]
    R --> A
    A -->|solo con etiqueta| D["Release en borrador"]
```

Para publicar una versión:

1. Cambia `PORT_VERSION` y `PORT_NOTES` en `src/port_version.h`, añade la versión a
   [CHANGELOG.es.md](../CHANGELOG.es.md) y a `CHANGELOG.md`, y haz push.
2. Sube la etiqueta: `v` y la misma versión. Si no coinciden, la ejecución se para.
3. A los pocos minutos hay un **borrador** en la página de releases, con los tres paquetes y sus notas,
   sacadas de `CHANGELOG.md`. Revísalo y publícalo: hasta entonces no lo ve nadie. Para ver antes las
   notas: `packaging/release-notes.sh`.

En GitHub no hay ROMs, así que el motor se prueba con `tests/engine_selftest.py`: un programita propio para
el 6809 que el motor traduce, compila y ejecuta, comparando la memoria con la esperada. Demuestra que el
compilador funciona en cada sistema. La [prueba de RAM](#verificacion-contra-mame) contra MAME hay que
seguir haciéndola en casa antes de la etiqueta.

<a id="recomp-launcher"></a>
### 🕹️ Recomp Launcher

[Recomp Launcher](https://recomplauncher.com/sdk) lee `recomplauncher.json`
(`packaging/recomplauncher.json`), que va en la raíz del paquete. Dice qué ficheros pedir, cómo preparar
el juego, de qué hacer copia y qué ajustes enseñar.

| Cuando lo arranca el launcher | Qué hace el motor |
|---|---|
| `RECOMPLAUNCHER_DATA` | Todo se escribe ahí: configuración, puntuaciones, estados, grabaciones, datos del juego. Manda sobre `portable.txt`. La carpeta `roms` es la de dentro |
| `RECOMPLAUNCHER` | `gng --prepare` escribe `progress 0.5 texto` y `wrong-input ID motivo`, y deja hecho `gng.cfg` para que el launcher pueda enseñar los ajustes |
| `RECOMPLAUNCHER_MODE=bigpicture` | Pantalla completa, sin cambiar el ajuste de quien juega |

- El launcher vuelve a preparar el juego tras cada actualización. El código ya compilado se aprovecha si
  sigue valiendo, y la versión elegida en el menú se mantiene mientras no se dé otro set de ROMs.
- Los ajustes son claves de `gng.cfg`, así que al añadir o cambiar una en `src/config.c` puede que haya
  que tocar también ese fichero. `python3 tools/check_launcher.py` comprueba que coinciden; con el
  [esquema del launcher](https://github.com/elripalda/RecompLauncher/blob/main/docs/recomplauncher.schema.json)
  como argumento, también el formato (necesita el paquete `jsonschema`).
- El código de salida 3 significa que no hay ningún juego preparado; el launcher se lo explica a quien
  juega.
- Para probarlo, descomprime el paquete y añade su carpeta (ver
  [Instalación](INSTALL.es.md#recomp-launcher)). Con una cuenta de desarrollador verificada, **Configuración >
  Desarrolladores > Añadir compilación** le da además una pestaña para desarrolladores, que lista lo que el
  launcher encuentra en el fichero. Sin esa cuenta, el apartado no aparece.

<a id="el-recompilador"></a>
## 🔁 El recompilador

`tools/recomp.py` traduce a C el programa principal del 6809 (`src/prepare/recomp.c` es lo mismo en C,
para el motor).

| Aspecto | Cómo lo resuelve |
|---|---|
| **Cobertura total** | Además del código al que se llega desde los puntos de entrada, traduce cada byte de la ROM que podría empezar una instrucción válida, así que cualquier destino de salto existe en C. Los saltos indirectos pasan por una tabla de despacho (`_dispatch.c`) |
| **Semántica exacta** | Registros y ALU en `src/cpu.h`, con los flags exactos (semiacarreo, desbordamiento, DAA...). Cada instrucción suma sus ciclos, así que interrupciones y ralentizaciones ocurren justo cuando ocurrían en la placa |
| **ROM por bancos** | La ventana 4000-5FFF tiene 5 páginas; cada página se traduce por separado y el registro de banco elige qué código se ejecuta |
| **Código en RAM** | Al arrancar, el juego copia a la RAM una rutina de comprobación de la ROM y la ejecuta allí. Se recompila desde su origen en la ROM y se asocia a su dirección en RAM (`ram_code` en `tools/versions.py`) |
| **Reparto** | El código va en 16 ficheros para compilarlos en paralelo |
| **Ganchos** | Una versión puede pedir que se llame a `gng_hook(id)` en una dirección (`hooks` en `tools/versions.py`, implementados en `src/debug.c`). El gancho puede leer y cambiar registros y decidir si se ejecuta la instrucción original |

| Id | Gancho | Uso |
|---|---|---|
| 1 | `HOOK_GOD_ENEMY` | Modo dios: saltarse la rutina de colisión Arthur–enemigos |
| 2 | `HOOK_GOD_SHOT` | Modo dios: saltarse la rutina de colisión Arthur–disparos enemigos |
| 3 | `HOOK_WIDE_VISIBLE` | 16:9: dar por visibles los objetos hasta 43 px más allá de cada borde (rutina 8e41). En el nivel 2, los pájaros que esperan a echar a volar (esperan a una altura provisional) conservan la visibilidad de la placa; pasada la casa de los Big Man ya esperan en su sitio y se ven llegar por el margen |
| 8 | `HOOK_CAM_MIN` | 16:9 JUGABLES: en el tope izquierdo de la cámara (`cmpd <$58`, rutina que la mueve a la izquierda) se deja pasar la comparación hasta 43 px por debajo del tope; en esa franja la cámara solo acompaña lo que Arthur anda, sin saltar a dejarlo en x = 128. Nunca baja del tope que había al empezar el tramo (nivel o vuelta tras morir): antes de eso hay zonas que el juego no espera enseñar y la cámara puede dar la vuelta por debajo de 0. Con la CÁMARA LIBRE de depuración no hay tope (por debajo de 0 la cámara da la vuelta) |
| 9 | `HOOK_CAM_MOVE` | 16:9 JUGABLES: justo después de mover la cámara, pone la posición que calculó el gancho 8, antes de que el juego mire si entra una columna nueva de fondo |
| 10 | `HOOK_EDGE` | 16:9 JUGABLES: los tres topes que paran a Arthur a 10 px del borde de la pantalla 4:3 (`cmpd #$000A`, y `#$0015` en gngc: andando a la derecha, a la izquierda y en el aire) se alejan 33 px, y así llega a 20 px del borde de la imagen. El juego no guarda fondo ahí, así que `video_edge_fill` (`src/video.c`) escribe antes esas columnas en la VRAM; si no puede, vale el tope de la placa |
| 11 | `HOOK_CAM_ARTHUR` | 16:9 JUGABLES: con Arthur en el margen izquierdo, `X de Arthur - cámara` es negativo y la placa (que compara sin signo) movería la cámara a la derecha; se toma como 0 |

Lo que hace el modo JUGABLES ha ido cambiando, y cada grabación tiene que reproducirse con las reglas con
que se jugó. `wide_edges` (`src/debug.c`) dice cuáles; se guarda en cada frame de la grabación, en el
bit 7 del byte 5 y en el byte 9:

| `wide_edges` | En la grabación | Qué añade |
|---|---|---|
| 0 | Byte 5, bit 7 a 0 | Lo de antes: ni ganchos 10 y 11, ni tope de cámara de cada nivel |
| 1 | Byte 5, bit 7 | Ganchos 10 y 11, tope de cámara de cada nivel y pájaros del nivel 2 a la vista pasada la casa de los Big Man |
| 2 | Byte 9, bit 0 | Suelo de los márgenes (`video_wide_fill`), bordes de `edge_tile` y los 20 px también en el castillo. No toca nada en el primer frame tras reaparecer, cuando la cámara sigue donde murió Arthur |
| 3 | Byte 9, bit 1 | Sin suelo de los márgenes en la casa de los Big Man (nivel 2, X 5184-5759): con él se salían de ella, al aire, bastante más que en la placa |
| 4 (ahora) | Byte 9, bit 2 | Los dos retoques al mapa de `video_map_fix`: fuera el medio arbusto del nivel 1 al principio del 2, y dos tiles más de piso en el 6 (columnas 490 y 491, fila 159) |

> [!IMPORTANT]
> Un cambio que altere la partida en JUGABLES necesita un número nuevo de `wide_edges`. Si no, las
> grabaciones hechas antes se desvían. En 4:3 y en PLACA no puede cambiar nada.

> [!WARNING]
> La marca de visible del gancho 3 la usan también los choques y la lógica de los enemigos, así que
> en 16:9 ampliado la partida puede ir algo distinta que en la placa. En 2026.12.08-5 se probó a
> dibujarlos sin decírselo al juego: el juego no anima ni mueve lo que está fuera de pantalla, y se
> veían quietos y parpadeando. Se descartó.

<a id="el-runtime"></a>
## 🧩 El runtime

| Fichero | Contenido |
|---|---|
| `src/runtime.c` | La placa: mapa de memoria, bancos, entradas, DIP switches, búfer de sprites, una IRQ por frame |
| `src/video.c` | Letras, tiles y sprites con prioridades y paleta; márgenes del 16:9 desde el mapa del nivel |
| `src/sound.c`, `src/z80.c`, `src/ym2203.c` | Placa de sonido: intérprete del Z80 y dos YM2203 (FM + SSG) escritos desde cero, mezcla estéreo y remuestreo |
| `src/version.c` | Tabla de versiones y carga de los datos de cada una |
| `src/transfer.c` | Cambio de versión en plena partida: arranca la otra versión a toda velocidad por detrás y restaura el estado de la partida |
| `src/debug.c` | Modo depuración (panel, trucos, selector de nivel, estados guardados) y ganchos |
| `src/replay.c` | Grabaciones (`.gnginp`): foto de la placa, entradas comprimidas por repeticiones, ficha y fotos para saltar y rebobinar |
| `src/export.c` | Exportación de una grabación a vídeo con ffmpeg (o a PNG + WAV) |
| `src/png_write.c` | Escritura de PNG para capturas y exportaciones (deflate propio, sin dependencias) |
| `src/achievements.c`, `src/ach_launcher.c` | [Logros](#logros) y récords, y su conexión con Recomp Launcher |
| `src/gamevars.h` | Nombres de las variables de RAM del juego |
| `src/platform.c` | Lo poco que cambia entre Linux y Windows: carpetas, listado de ficheros, hilos (sin SDL, así que también lo usa la versión sin ventana) |

### 16:9

El juego solo dibuja cada columna nueva del fondo justo antes de que entre, así que los márgenes se
leen del mapa del nivel en la ROM (bloques de 256×256, metatiles de 32×32, tiles de 16×16; formato en
[HARDWARE.es.md](HARDWARE.es.md#mapa-de-los-niveles)).

Para **dibujar** los márgenes, en JUGABLES y en PLACA:

1. En cada frame se compara el mapa decodificado con la RAM de vídeo, tolerando los tiles animados.
   Si no coinciden, los márgenes quedan en negro.
2. Pasado el principio o el final del nivel (en la ROM lo siguiente es otro) se sigue con piezas del
   propio: `edge_tile`.
3. Los sprites de los márgenes salen de la X de 9 bits de los sprites.

Para que además se **juegue** en ellos, solo en JUGABLES (`ampliado_como_la_placa = 0`):

1. El gancho 3 hace que el juego mantenga visibles los objetos un poco más lejos.
2. `video_wide_fill` escribe en la RAM de vídeo las columnas de los dos márgenes, para que los enemigos
   que hay ahí encuentren el suelo.
3. `video_edge_fill` hace lo mismo con las que va a pisar Arthur cerca de un borde, y los ganchos 10
   y 11 le dejan llegar.
4. `video_map_fix` repasa, al acabar cada frame, los dos sitios del mapa que en JUGABLES son distintos.

Lo que se ve y lo que se pisa sale de la misma función, `edge_tile`, para que no se separen. Con la
imagen girada o en el prototipo no se escribe nada y valen los topes de la placa.

El modo B (`wide_fix`) ya no está en el menú. Escribía el suelo, como hace ahora JUGABLES, y escondía a los
enemigos que esperan quietos; esto último sigue solo para reproducir sus grabaciones (byte 5, bit 5).

<a id="logros"></a>
### Logros

`src/achievements.c` compara la RAM de la placa con la del frame anterior, al acabar cada uno
(`ach_frame`). No escribe nada en ella, así que la partida es la misma. Las direcciones son iguales en
todas las versiones menos en el prototipo, que no tiene logros.

| Pieza | Dónde |
|---|---|
| Lista, detección, fichero, aviso y página del menú | `src/achievements.c` |
| Descripciones y demás textos | `ACH_*` en `src/lang_en.def` y `lang/`. Los títulos son canciones, iguales en todos los idiomas |
| Firma de cada línea, compartida con las puntuaciones | `src/sign.h` |
| Conexión con Recomp Launcher | `src/ach_launcher.c`, con la biblioteca [Recomp Achievements](../third_party/recomp-achievements/README.md). `make RECOMP_ACH=0` la deja fuera |
| Lista para la web del launcher | `tests/achievements_list.json`. Los nombres de los eventos son los de `logros.txt`: no cambiarlos nunca |

- **Prueba:** `make check-achievements` pone la placa en cada situación escribiendo en su RAM, en cada
  versión que tengas, y después hace de launcher (`tests/achievements_link.py`, solo en Linux y macOS).
  `GNG_WIDE=1` hace lo mismo con los márgenes JUGABLES.
- **En el launcher**, un truco o un estado cargado deja en Casual el resto de la sesión, y las piratas no
  envían nada. Mientras el launcher enseña los logros, nuestro aviso y nuestra página no salen.

### Grabaciones

```mermaid
flowchart LR
    H["Cabecera<br/>56 bytes"] --> F["Ficha<br/>512 bytes clave=valor"]
    F --> S["Foto de la placa<br/>(estado + trucos)"]
    S --> R["Frames<br/>10 bytes cada uno, RLE"]
```

- **Cabecera:** formato (`GNGINP02`; las `GNGINP01`, sin ficha, se siguen leyendo) y versión del
  juego y del port.
- **Ficha:** fecha, filtros al empezar y, al terminar, `frames`, `trucos`, `procesador_rapido`,
  `nivel_max` y `puntos`.
- **Foto:** la placa, los trucos y lo que recuerdan el 16:9 y los ganchos de un frame a otro
  (`rec_state_save`). Las grabaciones viejas solo traen la placa y se siguen viendo. Si cambian
  `wide_vars` o `mem`, subir el número de `MEM_MAGIC` (`src/replay.c`).
- **Por frame:** entradas, DIP, trucos, procesador rápido, objetos en márgenes, arma y
  nivel.
- **Reproductor:** guarda una foto completa (con la memoria del 16:9) cada `PLAY_KEY` = 60 frames.
  `play_seek` va a cualquier frame recalculando un tramo de 60 desde su foto, así que saltar o
  rebobinar da la misma RAM que verla de corrido.
- **Exportación** (`src/export.c`, sin SDL): dos pasadas. Primero el sonido a un WAV temporal y
  después las imágenes en crudo a ffmpeg por una tubería (`libx264 -preset veryfast -crf 22`, AAC).
  `GNG_X264` sustituye las opciones de vídeo, por ejemplo `GNG_X264="-c:v libx264 -preset slow -crf
  20"`. Sin ffmpeg, PNG + WAV.

<a id="el-frontend"></a>
## 🖥️ El frontend

| Fichero | Contenido |
|---|---|
| `src/main_sdl.c` | Ventana, bucle principal, teclas del port, presentación |
| `src/input.c` | Controles de los dos jugadores (teclado y hasta dos mandos), asignación, pulsos de moneda/empezar (4 frames pulsado y 3 suelto, como espera la rutina del monedero), reparto a los puertos de la placa: de pie → todo al P1 (turnos); mesa (`dsw2 & 0x04`) → el jugador 2 a su puerto. Cada tecla va a una sola acción |
| `src/menu.c`, `src/config.c` | Menú de configuración y `gng.cfg` |
| `src/lang.c` | Traducciones |
| `src/scores.c` | Histórico de puntuaciones (ver más abajo) |
| `src/loading.c`, `src/png.c` | Pantalla de carga; fondo PNG opcional leído con un decodificador propio (inflate propio, sin dependencias) |
| `src/crt.c` | Efecto CRT en la CPU (ver más abajo) |
| `src/port_version.h` | Versión del port y notas de la entrega, que se imprimen al arrancar |

### Puntuaciones

La tabla BEST RANKING del juego no se toca nunca. El port sigue el subestado `$05` en el game over:

```mermaid
flowchart LR
    A["2: entrada nueva<br/>en la tabla del juego"] --> B["3: iniciales"]
    B --> C["4: pantalla de continuar<br/>→ se apuntan los puntos ($68)"]
    C --> D["$02 deja de ser 2<br/>→ se añade lo que falte"]
```

- Al llegar a 4 las iniciales ya son definitivas, así que ahí se apuntan los puntos del jugador en
  curso, aunque luego se salga del juego o se reinicie durante la cuenta atrás.
- Al salir del modo partida se añade lo que falte, como el jugador que esperaba en una partida a
  dos (su bloque está en +0x3E0).
- Si entran en el top 10 de la versión, se añaden a `puntuaciones.txt` con las iniciales de la
  entrada nueva de la tabla del juego (o las últimas usadas).
- Cada línea acaba con una firma SipHash-2-4 (clave fija en `scores.c`); las que no cuadran se
  ignoran.

### CRT

`crt.c` genera la imagen al tamaño exacto del área de juego (el mismo que sin efectos, hasta 1344
líneas; por encima la escala la tarjeta gráfica) a partir de la de la placa:

- cada línea es un haz gaussiano cuyo grosor depende de su brillo;
- interpolación horizontal afilada;
- resplandor (difuminado de 5×3 en luz lineal);
- máscara de ranura y curvatura de barril con esquinas redondeadas.

Todo lo fijo (origen de cada píxel, máscara, viñeteado) va en tablas que solo se rehacen al cambiar
el tamaño o los ajustes; cada frame se reparte en hasta 8 hilos.

### Instalación

`instalar.sh` copia el ejecutable, los datos de las versiones de `build/versions.c` y las
traducciones, añade una entrada de escritorio y un icono (`tools/gng-recomp.svg`) y escribe
`desinstalar.sh`. El juego busca sus datos, por este orden, en `$GNG_DATA`,
`$XDG_DATA_HOME/gng-recomp/data`, `~/.local/share/gng-recomp/data`,
`<exe>/../share/gng-recomp/data` y `<exe>/data`.

<a id="verificacion-contra-mame"></a>
## ✅ Verificación contra MAME

Los scripts Lua de `mame/` juegan en MAME la misma partida que el port y vuelcan lo necesario para
comparar.

```mermaid
flowchart LR
    I["Entradas<br/>(guion o grabación)"] --> M["MAME + script Lua"]
    I --> P["gng_headless"]
    M --> RM["RAM de MAME<br/>por frame"]
    P --> RP["RAM del port<br/>por frame"]
    RM --> C{"compare_ram_frames.py"}
    RP --> C
    C -->|todo igual| OK["✅ Idéntica"]
    C -->|diferencia| KO["Primer frame distinto<br/>y sus direcciones"]
```

### RAM, frame a frame (la prueba principal)

Juega `tests/partida.txt` (moneda, start y joystick en frames fijos) en los dos lados:

```bash
mame gngb -rompath roms -plugins -noplugin data -nothrottle -sound none \
     -seconds_to_run 25 -autoboot_script mame/ram_frames.lua      # → out/ram_mame.bin
./build/gng_headless --ramframes 1289 1309 out/ram_port.bin tests/partida.txt
python3 tools/compare_ram_frames.py out/ram_mame.bin out/ram_port.bin
```

> [!IMPORTANT]
> Todos los frames tienen que salir «igual». Esta prueba se pasa antes de cada entrega.

### RAM en una partida entera (la prueba larga)

La prueba corta solo cubre unos segundos del primer nivel. Esta usa una partida de verdad, jugada
por una persona y tan larga como se quiera:

```bash
./build/gng --grabar        # jugar desde el encendido; salir o F9 para parar
./build/gng_headless --prueba-larga ~/.config/gng-recomp/grabaciones/FICHERO.gnginp
mame gngb -rompath roms -plugins -noplugin data -nothrottle -sound none \
     -video none -autoboot_script mame/prueba_larga.lua             # → out/ram_mame_largo.bin
python3 tools/compare_ram_frames.py --resumen out/ram_mame_largo.bin out/ram_port_largo.bin
```

1. **`gng --grabar`** empieza a grabar antes del primer frame de la placa. Hay que jugar en 4:3 (o
   en 16:9 con `ampliado_como_la_placa = 1`), sin trucos y sin procesador rápido.
2. **`--prueba-larga`** reproduce la grabación y escribe las entradas en cada cambio en
   `out/entradas_largas.txt` (con los DIP en la cabecera) y la RAM del port en cada frame en
   `out/ram_port_largo.bin`. Se para en el primer frame con trucos, procesador rápido, objetos en
   los márgenes del 16:9 o DIP cambiados.
3. **`mame/prueba_larga.lua`** pone los mismos DIP, mete las mismas entradas bit a bit y se cierra
   solo al final.
4. **La comparación** lee los dos ficheros poco a poco y dice cuántos frames coinciden y el primero
   que no, con sus direcciones.

> [!NOTE]
> Los ficheros de RAM ocupan unos 8 KB por frame: unos 175 MB por cada 6 minutos de partida.

### Vídeo, audio, decodificador y ciclos

| Qué | Cómo |
|---|---|
| **Vídeo** | `mame/dump_frame.lua` captura frames en MAME; `tools/render_frame.py` dibuja la misma memoria con el código de vídeo del port. Tienen que coincidir píxel a píxel (salvo los sprites en movimiento, que van con un frame de retraso) |
| **Audio** | Ver los comandos de abajo. `mame/sonidos.lua` con `tests/sonidos_*.txt` inyecta comandos de sonido durante el test de RAM del arranque, para comparar la placa de sonido sola |
| **Decodificador** | `tools/trace_mame.sh` registra las instrucciones que ejecuta MAME; `tools/check_trace.py` y `tools/check_decoder.py` comparan con ellas el decodificador del port |
| **Ciclos** | `mame/ciclos.lua` + `tools/compare_ciclos.py` |

```bash
mame gngb -rompath roms -plugins -noplugin data -nothrottle \
     -wavwrite out/mame_partida.wav -seconds_to_run 38 -autoboot_script mame/partida.lua
./build/gng_headless --wav 2200 out/partida.wav tests/partida.txt
python3 tools/compare_audio.py out/mame_partida.wav out/partida.wav out/comparacion.png
```

<a id="la-version-sin-ventana"></a>
## 🤖 La versión sin ventana

`build/gng_headless` ejecuta el juego sin ventana ni dispositivo de sonido. Como último argumento se
puede dar un guion (como `tests/partida.txt`) para reproducir pulsaciones grabadas.

| Opción | Uso |
|---|---|
| `--ramframes A B fichero` | Volcar la RAM entre dos frames (para comparar con MAME) |
| `--prueba-larga GRABACIÓN` | Preparar la prueba larga contra MAME (ver arriba) |
| `--anchoppm A B dir [guion]` | Guardar la imagen 16:9 (PPM) de cada frame entre A y B |
| `--grabar FICHERO` / `--reproducir FICHERO` | Grabar la ejecución en un `.gnginp` / reproducir uno (en cualquier modo; los frames siguen la numeración de la grabación). Con `GNG_RECF=N` dice qué frame de la placa es el frame N de la grabación (el contador **F** de la pantalla) |
| `--exportar GRABACIÓN SALIDA [--sin-filtros]` | Exportar a vídeo. Sin ficha, los filtros salen de `GNG_EXPORT_LOOK="16:9,aspecto43,scanlines,crt,curvatura"`; `GNG_REC_META` cambia la ficha de las grabaciones de prueba |
| `--film frames paso carpeta` | Guardar frames para `tools/film.py` |
| `--wav frames fichero` | Grabar el audio (`--salida 1` estéreo, `--hq` alta calidad) |
| `--latch fichero` | Inyectar comandos de sonido en vez de jugar |
| `--version id` | Elegir la versión (p. ej. `makaimurg`) |
| `--nivel n`, `--arma n`, `--dios` | Modo depuración: nivel inicial, arma, modo dios |
| `--dsw XXYY` | DIP switches en hexadecimal: DSW1 = XX, DSW2 = YY |
| `--ciclos frames fichero` | Estado de la CPU por frame para `tools/compare_ciclos.py` |
| `--render captura png` | Dibujar una captura con el código de vídeo del port |

<a id="anadir-una-version"></a>
## ➕ Añadir una versión

1. **Mira qué chips cambian** respecto a gngb (CRC, parecido).
2. **Localiza sus datos** con `python3 tools/find_version_data.py gg4 gg3 gg5`: encuentra
   `ram_code` y las direcciones de los ganchos. Si no tiene código en RAM: `ram_code="ninguno"`.
3. **Añade la entrada** en `tools/versions.py` y en `src/prepare/versions.c`, con el nombre en inglés, y
   sus traducciones en `lang/*.txt`. `make` solo compila lo nuevo.
4. **Comprueba** con `make check-prepare` que las dos tablas coinciden.

<a id="idiomas"></a>
## 🌍 Idiomas

- El inglés va dentro del programa (`src/lang_en.def`) y es la base: lo que le falte a una
  traducción sale en inglés.
- Los demás idiomas son ficheros de texto en `lang/` con líneas `CLAVE = TEXTO`, y no hace falta
  recompilar. Para añadir uno, saca los textos en inglés con
  `python3 tools/check_lang.py --template > lang/fr.txt` (francés, en este ejemplo) y traduce la
  parte derecha.
- `python3 tools/check_lang.py lang/xx.txt` avisa de claves que faltan o sobran, `%d`/`%s` que no
  coinciden y textos que no caben en pantalla.

**Las letras.** La fuente de la ROM solo tiene mayúsculas, números y unos pocos signos:

| Carácter | Cómo se dibuja |
|---|---|
| Tildes, diéresis, Ñ, Ç | Encima (o debajo) de la letra de la ROM |
| ¿ ¡ | ? y ! girados |
| Flecha abajo | La flecha arriba de la ROM girada |
| Cirílico iguales a una latina (А, В, Е, К, М...) | Esa letra de la ROM (`src/cyr_font.h`) |
| И, Я | La N y la R de la ROM dadas la vuelta |
| Resto del cirílico | Dibujadas por el port con el mismo estilo de trazos de 2 píxeles, también para la fuente propia del port y la pequeña del panel |

<a id="windows"></a>
## 🪟 Windows

- `src/platform.c` reúne todo lo que cambia (carpetas, listado de ficheros, hilos); lo demás es C
  portable y SDL2.
- **En Windows**, con MSYS2 (terminal MINGW64), `make` compila `build/gng.exe`, le mete el icono
  (`src/gng.rc`, `tools/gng-recomp.ico`) y copia `SDL2.dll`.
- **Desde Linux**, con mingw-w64 (`sudo pacman -S mingw-w64-gcc wine`) y el paquete
  `SDL2-devel-2.x-mingw` de las versiones publicadas de SDL:
  - `make win SDL2_MINGW=/ruta/x86_64-w64-mingw32` compila `build/win/gng.exe` (objetos en
    `build/win/`, para no mezclarse con los de Linux) y copia `SDL2.dll`;
  - se prueba desde la raíz del proyecto con `wine build/win/gng.exe`;
  - `CONSOLE=1` deja la ventana de consola para ver los mensajes.
- `instalar.bat` / `instalar.ps1` instalan por usuario (sin administrador) en
  `%LOCALAPPDATA%\Programs\gng-recomp`, con accesos directos en el menú Inicio y una entrada en
  Aplicaciones instaladas (`HKCU\...\Uninstall\gng-recomp`).

<a id="probar-en-otras-distribuciones"></a>
## 🐧 Probar en otras distribuciones

`tools/probar_distros.sh [debian ubuntu fedora arch]` comprueba que la guía de instalación funciona
en cada distribución:

1. Arranca un contenedor desechable por distribución (podman o docker), con el proyecto montado en
   solo lectura.
2. Instala solo los paquetes de la guía de instalación.
3. Ejecuta dentro `tools/prueba_compilacion.sh`, que compila desde una copia limpia (como un
   `git clone`: sin `build/`, `out/` ni ROMs en el árbol), comprueba que no hay avisos del
   compilador, pasa la prueba de RAM contra MAME (si existe `out/ram_mame.bin`) y prueba
   `instalar.sh` y `desinstalar.sh`.

Los registros van a `out/distros/<distro>.log`. `tools/prueba_compilacion.sh` también vale solo,
para comprobar que un clon recién descargado compila en tu equipo.

<a id="historia-del-proyecto"></a>
## 📜 Historia del proyecto

Por fases. Lo que trajo cada versión publicada está en el [historial de versiones](../CHANGELOG.es.md).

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
| 17-25 | Otras distribuciones, Windows, macOS, cirílico y ruso, mando completo, VSync |
| Después | Estados en ranuras, grabación y reproductor de partidas, exportación a vídeo, prueba larga contra MAME, 16:9 jugable hasta los bordes, logros y récords |
| Motor | Herramientas en C, motor sin el juego con TinyCC dentro, carpeta `roms` y `gng --prepare`, ROMs en 7z, Recomp Launcher, inglés como idioma base |

---

<div align="center">
<sub>[🏠 README](../README.es.md) · [🚀 Instalación](INSTALL.es.md) · [🎮 Manual](MANUAL.es.md) · [💾 ROMs](../roms/README.es.md) · **🛠️ Desarrollo** · [🔌 Hardware](HARDWARE.es.md)</sub>
</div>
