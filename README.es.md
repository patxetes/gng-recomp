<div align="center">

# 👻 gng-recomp

**La recreativa *Ghosts'n Goblins* (Capcom, 1985) como programa nativo, recompilada desde su código 6809 original**

![C](https://img.shields.io/badge/C-gcc%20%7C%20clang-A8B9CC?logo=c&logoColor=white)
![Python](https://img.shields.io/badge/Python-3-3776AB?logo=python&logoColor=white)
![SDL2](https://img.shields.io/badge/SDL-2-1F4F8F)
![Plataformas](https://img.shields.io/badge/plataformas-Linux%20%7C%20Windows%20%7C%20macOS-555)
![Versión](https://img.shields.io/badge/versión-2026.12.28--4-blue)
![Verificado](https://img.shields.io/badge/RAM-idéntica%20a%20MAME-success)
![Licencia](https://img.shields.io/badge/licencia-GPL--3.0-green)

**[Read in English](README.md)**

</div>

No es un emulador. El programa de la placa original se ha traducido a C instrucción a instrucción y
se compila como cualquier otro programa. Se juega exactamente igual que la recreativa (su memoria se
compara byte a byte con MAME) y añade algunos extras modernos.

> [!IMPORTANT]
> **Proyecto no oficial, sin relación con Capcom.** Este repositorio **no incluye el juego**:
> necesitas tus propias ROMs (el contenido de los chips de la placa original). Sin ellas no
> funciona.

<a id="contenido"></a>
## 📑 Contenido

- [🎮 Qué es](#que-es)
- [⚙️ Cómo funciona](#como-funciona)
- [✨ Funciones](#funciones)
- [🚀 Puesta en marcha](#puesta-en-marcha)
- [🧭 Filosofía](#filosofia)
- [📚 Documentación](#documentacion)
- [⚖️ Licencia y derechos de autor](#licencia)

<a id="que-es"></a>
## 🎮 Qué es

*Ghosts'n Goblins* (*Makaimura* en Japón) es la recreativa de Capcom de 1985 en la que Sir Arthur
cruza cementerios, bosques y castillos para rescatar a la princesa, y pierde la armadura al primer
golpe.

gng-recomp ejecuta ese programa original de forma nativa:

- **El juego de verdad.** El mismo código, los mismos tiempos, las mismas ralentizaciones y los
  mismos fallos. Se ha comparado con MAME byte a byte, frame a frame.
- **Las 14 versiones conocidas** en un solo ejecutable: mundiales, americana, japonesas, prototipo y
  piratas. Se eligen en un menú.
- **Comodidades modernas:** 16:9, sonido estéreo, efectos de monitor CRT, mandos, grabación de
  partidas, exportación a vídeo y menús en castellano, inglés y ruso.

<a id="como-funciona"></a>
## ⚙️ Cómo funciona

Al compilar, tus ROMs se convierten en un programa normal. Las herramientas reconocen cada chip,
traducen el código del procesador a C y extraen los gráficos y el sonido.

```mermaid
flowchart LR
    A["Tus ROMs<br/>(gngb.zip...)"] -->|reconoce cada chip por su CRC| B["build_versions.py"]
    B -->|código 6809| C["recomp.py<br/>6809 → C con ciclos exactos"]
    B -->|gráficos, sonido, mapas| D["Datos de cada versión"]
    C --> E["gcc"]
    D --> E
    E --> F["build/gng<br/>el juego, nativo"]
```

| Parte de la placa | Cómo la hace el port |
|---|---|
| 🧠 **CPU principal** (Motorola 6809) | Recompilada a C. Cada instrucción posible de la ROM, con los flags y los ciclos exactos, así que los tiempos coinciden con los de la placa |
| 🔊 **Placa de sonido** (Z80 + 2 × YM2203) | Emulada, con un sintetizador FM/SSG escrito desde cero y calibrado contra MAME |
| 🖼️ **Vídeo** | Reimplementación del hardware de tiles y sprites, comprobada píxel a píxel con capturas de MAME |
| ✅ **Verificación** | Una versión sin ventana juega una partida grabada y vuelca la RAM en cada frame; tiene que ser idéntica a la de MAME |

Los detalles están en la [documentación de desarrollo](docs/DEVELOPMENT.es.md).

### Dos formas de compilarlo

| | Qué sale | ¿Se puede compartir? |
|---|---|---|
| 🧱 **Normal** (`make`) | Un ejecutable con el juego dentro, hecho a partir de tus ROMs | ❌ Lleva el juego dentro |
| ⚙️ **Motor** (`make engine`) | El mismo port sin nada del juego. Lleva dentro un pequeño compilador de C y construye el juego con tus ROMs la primera vez que lo abres | ✅ No lleva código ni datos del juego |

Los dos se juegan exactamente igual. En el menú, **ACERCA DE** dice cuál tienes. El motor es lo
que llevan las [descargas listas para usar](docs/INSTALL.es.md#paquete-del-motor).

<a id="funciones"></a>
## ✨ Funciones

| | Función | Qué hace |
|---|---|---|
| 🕹️ | **14 versiones** | Mundiales 1 a 4, americana (Taito), japonesas A, B, C y G, el prototipo y cuatro piratas |
| 🔀 | **Cambio de versión en plena partida** | El cambio se hace al morir o al acabar el nivel, y sigues en el mismo sitio con tus vidas y tus puntos |
| 🖥️ | **Modo 16:9** | 43 píxeles más de escenario a cada lado, leídos del mapa del nivel en la ROM. Con **MÁRGENES** eliges: igual que la placa, o los enemigos llegando por los márgenes (JUGABLES) y Arthur llegando casi al borde de la imagen |
| 🎧 | **Sonido estéreo** | Las 12 voces de la placa repartidas en estéreo (el original es mono), con remuestreo de alta calidad |
| 📺 | **Efectos CRT** | Scanlines, monitor CRT (máscara, resplandor, haz que engorda con el brillo) y curvatura, combinables |
| 🎮 | **Controles** | Teclado y hasta dos mandos, configurables para los dos jugadores |
| 🏆 | **Histórico de puntuaciones** | Las 10 mejores de cada versión, guardadas solas y marcadas si hubo trucos |
| 🏅 | **Logros** | [22, cada uno con el nombre de una canción](docs/MANUAL.es.md#logros), y dos tablas de récords: puntuación y nivel 1 más rápido. También funcionan en Recomp Launcher, con sus clasificaciones |
| 🐞 | **Modo depuración** | Vidas infinitas, tiempo parado, modo dios, selector de nivel, cambio de arma, estados guardados (10 ranuras por versión) y una cámara libre, por curiosidad |
| ⏺️ | **Grabación de partidas** | Una partida en pocos KB, para volver a verla tal cual: rebobinado, avance rápido, imagen a imagen, salto a un tiempo y tomar el control |
| 🎬 | **Exportar a vídeo** | Cualquier grabación a MP4 1080p con sonido, con o sin filtros (necesita ffmpeg) |
| 📸 | **Capturas** | Mayús+F12 guarda un PNG a la resolución de la placa |
| ⏳ | **Pantalla de carga** | Durante el test de memoria de la placa, con una imagen tuya de fondo si quieres |
| ⚙️ | **Motor sin el juego** | Dejas tus ROMs (zip o 7z) en una carpeta y lo abres: sin instalar compiladores ni herramientas |
| 📦 | **Instalador** | Pone el juego en el menú de aplicaciones (Linux) o en el menú Inicio (Windows), con su icono |
| 🌍 | **Idiomas** | Inglés, castellano y ruso; se añaden más con un fichero de texto |

<a id="puesta-en-marcha"></a>
## 🚀 Puesta en marcha

Hace falta un ordenador con **Linux** (probado en Arch/EndeavourOS, Debian, Ubuntu y Fedora) o
**Windows** (con MSYS2). En **macOS** debería funcionar, pero aún no se ha probado.

1. **Instala las dependencias:** compilador de C, `make`, Python 3 con NumPy y Pillow, y SDL2. Es
   un solo comando por distribución.
2. **Copia tus ROMs** en `roms/`. Como mínimo **`gngb.zip`**; las demás versiones son opcionales.
3. **Compila** con `make -j$(nproc)`. Tarda entre medio minuto y unos minutos.
4. **Juega** con `./build/gng`, o instálalo con `./instalar.sh` para tenerlo en el menú de
   aplicaciones. Una vez instalado ya no hacen falta ni las ROMs ni la carpeta del proyecto.

> [!TIP]
> **Lo más fácil, sin compilar nada:** en Windows, o en Linux x64 o ARM64 (una consola portátil, por
> ejemplo), descarga el [paquete del motor](docs/INSTALL.es.md#paquete-del-motor), deja tu ROM en su
> carpeta `roms` y ábrelo. También funciona con [Recomp Launcher](docs/INSTALL.es.md#recomp-launcher).

Los comandos exactos de cada sistema están en la [guía de instalación](docs/INSTALL.es.md), y las
ROMs de cada versión en la [guía de ROMs](roms/README.es.md).

<a id="filosofia"></a>
## 🧭 Filosofía

1. **Lo primero, la fidelidad.** La lógica del juego es el programa 6809 original, no una
   reimplementación. No se «mejora» la jugabilidad: si la recreativa lo hacía, el port también.
2. **Los extras son opcionales y van fuera del juego.** El 16:9, el estéreo o los efectos CRT se
   añaden *alrededor* del código original. Con la configuración de serie tienes la recreativa tal
   cual. La única excepción también es opcional: los márgenes JUGABLES del 16:9 retocan un poco el juego
   para que lo que hay a los lados se vea llegar y se pueda pisar. El manual
   [explica qué cambia](docs/MANUAL.es.md#margenes-jugables).
3. **Nada del juego en el repositorio.** Solo se publican las herramientas y el código del port.
   Cada cual construye el juego con sus ROMs. El único programa compilado que se distribuye es el
   motor, porque no lleva nada del juego dentro.
4. **Fácil para cualquiera.** Cuatro paquetes, unos pocos comandos para copiar y pegar, y un
   instalador.

<a id="documentacion"></a>
## 📚 Documentación

| Documento | Contenido |
|---|---|
| 🚀 [Guía de instalación](docs/INSTALL.es.md) | Dependencias, ROMs, compilación, instalación y problemas habituales |
| 🎮 [Manual de uso](docs/MANUAL.es.md) | Controles, menú, vídeo, grabaciones, puntuaciones, logros y modo depuración |
| 💾 [Guía de ROMs](roms/README.es.md) | Las 14 versiones: qué cambia en cada una y curiosidades |
| 🛠️ [Desarrollo](docs/DEVELOPMENT.es.md) | Cómo está hecho: recompilador, verificación contra MAME, herramientas, código |
| 🔌 [Notas del hardware](docs/HARDWARE.es.md) | La placa, mapas de memoria, variables de RAM, DIP switches y mapas de los niveles |
| 📜 [Historial de versiones](CHANGELOG.es.md) | Qué trae cada versión |

<a id="licencia"></a>
## ⚖️ Licencia y derechos de autor

El **código de este proyecto** es software libre bajo la **Licencia Pública General de GNU, versión
3 o posterior** (ver [`LICENSE`](LICENSE)).

| Código de otros, en el motor | Licencia |
|---|---|
| [TinyCC](https://github.com/TinyCC/tinycc) (se descarga al compilar) | LGPL 2.1 |
| [LZMA SDK](https://www.7-zip.org/sdk.html), de Igor Pavlov ([`third_party/lzma`](third_party/lzma/README.md)) | Dominio público |
| [Recomp Achievements](https://github.com/elripalda/RecompAchievements), de Ripalda ([`third_party/recomp-achievements`](third_party/recomp-achievements/README.md)) | La suya, que permite usarla en juegos GPL |
| [rcheevos](https://github.com/RetroAchievements/rcheevos) y [cJSON](https://github.com/DaveGamble/cJSON), dentro de ella | MIT |

> [!CAUTION]
> *Ghosts'n Goblins* y *Makaimura* son marcas de **Capcom**. El programa del juego, sus gráficos,
> su música y su sonido pertenecen a sus dueños, **no forman parte de este repositorio** y no están
> cubiertos por su licencia. Lo que compiles con tus ROMs lleva dentro el propio juego: es para tu
> uso personal y no se puede compartir.

Este proyecto se apoya en el trabajo de los desarrolladores de [MAME](https://www.mamedev.org/),
cuyo driver `gng` es la referencia del hardware y de la lista de versiones, y cuyo emulador se ha
usado para verificar el port.
