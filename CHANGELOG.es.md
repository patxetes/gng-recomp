<div align="center">

# 📜 Historial de versiones

**Qué trae cada versión publicada, de la más nueva a la más vieja**

<sub>[🏠 README](README.es.md) · [🚀 Instalación](docs/INSTALL.es.md) · [🎮 Manual](docs/MANUAL.es.md) · [💾 ROMs](roms/README.es.md) · [🛠️ Desarrollo](docs/DEVELOPMENT.es.md) · [🔌 Hardware](docs/HARDWARE.es.md) · **📜 Historial** · [Read in English](CHANGELOG.md)</sub>

</div>

El número de cada versión es su fecha y el orden dentro de ese día: la 2026.12.28-4 es la cuarta del 28 de
diciembre de 2026. Faltan números porque no todas se publican. Los paquetes están en la
[página de releases](https://github.com/patxetes/gng-recomp/releases).

## [2026.12.28-4](https://github.com/patxetes/gng-recomp/releases/tag/v2026.12.28-4) · 2026-12-28

- 🏅 **Logros:** 22, cada uno con el nombre de una canción, con aviso en pantalla y su propia página en el menú ([manual](docs/MANUAL.es.md#logros)).
- 🏅 **Récords:** dos tablas, con tus diez mejores puntuaciones y tus diez tiempos más rápidos en el nivel 1.
- También funcionan en Recomp Launcher, que los enseña él.

## [2026.12.28-3](https://github.com/patxetes/gng-recomp/releases/tag/v2026.12.28-3) · 2026-12-28

- 🖥️ **16:9 rehecho:** bordes de los niveles, cámara y suelo de los márgenes. **MÁRGENES** pasa a ser PLACA (la partida exacta de la recreativa) o JUGABLES (los enemigos se ven llegar y Arthur se acerca más a los bordes); sustituye a A y B ([qué cambia](docs/MANUAL.es.md#margenes-jugables)).
- 🐛 Exportar un vídeo ya no deja puestos los trucos de esa grabación.
- 🐛 Cambiar de versión termina la grabación en curso.
- 📦 Pasos de preparación más claros en Recomp Launcher, y cómo instalar el juego desde su catálogo.

## [2026.12.22-4](https://github.com/patxetes/gng-recomp/releases/tag/v2026.12.22-4) · 2026-12-22

- 🖥️ VSync deja de ser experimental.

## [2026.12.22-3](https://github.com/patxetes/gng-recomp/releases/tag/v2026.12.22-3) · 2026-12-22

Versión previa.

- 📦 Paquetes listos para usar para Linux x64 y Windows x64, además de ARM64.
- 📦 El motor funciona con [Recomp Launcher](https://recomplauncher.com): preparación, ajustes y partidas.
- 💾 Las ROMs pueden ir en 7z además de en zip. Si un fichero no vale, el aviso dice por qué.
- 🐛 Un set parcial añadido después encuentra los chips de su padre.

## [2026.12.21-4](https://github.com/patxetes/gng-recomp/releases/tag/v2026.12.21-4) · 2026-12-21

Versión previa, para Linux ARM64.

- ⚙️ **Motor sin el juego:** un programa que no lleva nada del juego y lo construye con tus ROMs la primera vez que lo abres. Lleva dentro un pequeño compilador de C (TinyCC), así que no hay que instalar nada más.
- ☰ Página **ACERCA DE** en el menú: versión, tipo de ejecutable y web.
- 🌍 El inglés pasa a ser el idioma base. La primera vez, el menú usa el idioma del sistema.
- 🐛 El motor funciona también en sistemas con SELinux.

## [2026.12.16-11](https://github.com/patxetes/gng-recomp/releases/tag/v2026.12.16-11) · 2026-12-16

- 🖥️ **16:9: elige cómo se portan los márgenes.** PLACA es la partida exacta de la recreativa, en A se ven llegar los enemigos y B tiene menos fallos. (Desde la 2026.12.28-3 son PLACA y JUGABLES.)
- 🖥️ En A y B la cámara puede retroceder el ancho del margen, para alcanzar las escaleras que se ven a la izquierda.
- 🐞 **CÁMARA LIBRE** en el modo depuración, por curiosidad.
- 🐛 Los pájaros del nivel 2 ya no saltan de altura al aparecer en los márgenes.
- 🐛 Bandas negras en las ventanas del nivel 2.

## [2026.12.15-1](https://github.com/patxetes/gng-recomp/releases/tag/v2026.12.15-1) · 2026-12-15

- 📁 **Modo portable:** con un `portable.txt` vacío junto al programa, todo se guarda en esa carpeta.
- ☰ El stick izquierdo también mueve los menús, CARGAR vuelve a ESTADOS Y GRABACIONES y CONTROLES enseña flechas de verdad.
- 📸 F12 funciona también con el menú abierto, y lo guarda.
- ✅ `gng --grabar` graba desde el encendido, para comparar una partida entera con MAME.
- 📚 Toda la documentación rehecha, en inglés y castellano.

## [2026.12.09-8](https://github.com/patxetes/gng-recomp/releases/tag/v2026.12.09-8) · 2026-12-09

- 💾 **Estados guardados:** 10 ranuras por versión (F6 / Mayús+F6 para cambiar).
- ☰ Menú nuevo **ESTADOS Y GRABACIONES**.
- ⏺️ **Reproductor de grabaciones:** rebobinado y avance hasta x8, pausa, imagen a imagen, salto a un tiempo y tomar el control.
- ⏺️ Cada grabación guarda la fecha, los filtros y un resumen de la partida.
- 🎬 **Exportar a vídeo:** MP4 1080p con sonido, con o sin filtros (necesita ffmpeg).
- 🐛 En 16:9, gráficos equivocados en los márgenes después de rebobinar.

## [2026.12.08-4](https://github.com/patxetes/gng-recomp/releases/tag/v2026.12.08-4) · 2026-12-08

- 📸 **Capturas de pantalla** con F12, a la resolución de la placa.
- ⏺️ **Grabación de partidas:** F9 graba y F10 ve la última. Guardan las pulsaciones, no un vídeo, así que son la misma partida exacta en pocos KB.
- 🎮 **INICIO RÁPIDO** (desactivado de serie): empezar mete la moneda si no hay créditos.
- 🎮 Las acciones de depuración pueden ir en cualquier botón libre del mando.
- 🔤 Letra del menú más fina, y etiquetas completas en la página DEPURACIÓN.
- 🐛 El botón pulsado al cerrar el menú ya no llega al juego.
- 🐛 En 16:9, los márgenes pasaban a 4:3 en algunos puntos exactos.

## [2026.12.06-7](https://github.com/patxetes/gng-recomp/releases/tag/v2026.12.06-7) · 2026-12-06

- 🖥️ **VSync**, experimental: la imagen sigue al monitor y el juego, a su sonido.
- 🐛 En 16:9, el margen derecho enseñaba otro escenario al empezar la partida.

## [2026.12.06-5](https://github.com/patxetes/gng-recomp/releases/tag/v2026.12.06-5) · 2026-12-06

- 🎮 **Todo desde el mando:** Select+Start abre el menú, los botones superiores y los gatillos llevan los trucos del modo depuración, y el menú tiene una página DEPURACIÓN.
- ⌨️ Esc pregunta antes de salir.
- 🐛 Arreglos en el 16:9.

## 2026.12.05-13 · 2026-12-05

- 🪟 **Windows:** compilación con MSYS2, instalador e icono.
- 🌍 Menús en **ruso**, con letras cirílicas.
- 🍎 **macOS:** guía de compilación, aún sin probar en un Mac.

## [2026.12.03-1](https://github.com/patxetes/gng-recomp/releases/tag/v1.0) · 2026-12-03

Primera versión pública, para Linux: el juego recompilado desde su código 6809, con la misma RAM que MAME frame a frame.

- 🕹️ 14 versiones en un solo programa, con cambio de una a otra en plena partida.
- 🖥️ Modo 16:9 y efectos CRT.
- 🎧 Sonido estéreo.
- 🎮 Controles configurables, histórico de puntuaciones, modo depuración e instalador.

---

<div align="center">
<sub>[🏠 README](README.es.md) · [🚀 Instalación](docs/INSTALL.es.md) · [🎮 Manual](docs/MANUAL.es.md) · [💾 ROMs](roms/README.es.md) · [🛠️ Desarrollo](docs/DEVELOPMENT.es.md) · [🔌 Hardware](docs/HARDWARE.es.md) · **📜 Historial**</sub>
</div>
