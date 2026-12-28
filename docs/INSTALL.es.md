<div align="center">

# 🚀 Guía de instalación

**De tus ROMs al juego funcionando, en unos pocos comandos**

<sub>[🏠 README](../README.es.md) · **🚀 Instalación** · [🎮 Manual](MANUAL.es.md) · [💾 ROMs](../roms/README.es.md) · [🛠️ Desarrollo](DEVELOPMENT.es.md) · [🔌 Hardware](HARDWARE.es.md) · [Read in English](INSTALL.md)</sub>

</div>

No hace falta saber programar: son unos pocos comandos que se copian y se pegan en una terminal. El
juego **se compila en tu equipo a partir de tus ROMs**, porque el programa resultante lleva dentro el
juego y no se puede distribuir.

**Lo más fácil es el [paquete del motor](#paquete-del-motor)**, que no necesita instalar nada: no lleva
nada del juego y lo construye él solo con tus ROMs. Lo hay para Linux (x64 y ARM64) y Windows (x64). El
resto de esta guía es para compilar tú el port.

```mermaid
flowchart LR
    A["1. Dependencias"] --> B["2. Proyecto"]
    B --> C["3. ROMs en roms/"]
    C --> D["4. make"]
    D --> E["5. Jugar"]
    E -.->|opcional| F["6. Instalar"]
```

- [🐧 Linux](#linux)
- [🪟 Windows](#windows)
- [🍎 macOS](#macos)
- [⚙️ Paquete del motor](#paquete-del-motor), también [con Recomp Launcher](#recomp-launcher)
- [📁 Dónde se guarda cada cosa](#donde-se-guarda)
- [🆘 Si algo no funciona](#problemas)

<a id="linux"></a>
## 🐧 Linux

<a id="1-instala-lo-necesario"></a>
### 1. Instala lo necesario

El juego se compila con un compilador de C y `make`. Las herramientas que preparan los datos de las
ROMs están en Python (con NumPy y Pillow) y la ventana y el sonido usan SDL2. Copia la línea de tu
distribución:

**Arch, EndeavourOS, Manjaro**
```bash
sudo pacman -S --needed base-devel git python python-numpy python-pillow sdl2
```

**Debian, Ubuntu, Linux Mint**
```bash
sudo apt install build-essential git python3 python3-numpy python3-pil libsdl2-dev
```

**Fedora**
```bash
sudo dnf install gcc make git python3 python3-numpy python3-pillow SDL2-devel
```

Si tu sistema usa `sdl2-compat` en lugar de SDL2, también vale. Estas listas están probadas en
Debian estable, Ubuntu 24.04 y Fedora con
[`tools/probar_distros.sh`](DEVELOPMENT.es.md#probar-en-otras-distribuciones).

> [!TIP]
> Para **exportar las grabaciones a vídeo** hace falta además **ffmpeg** (el paquete se llama
> `ffmpeg` en las tres distribuciones). El juego funciona sin él.

### 2. Descarga el proyecto

```bash
cd ~
git clone https://github.com/patxetes/gng-recomp.git
cd gng-recomp
```

También puedes descargar el zip desde la página de GitHub (**Code > Download ZIP**),
descomprimirlo y abrir una terminal en la carpeta.

### 3. Pon tus ROMs

Copia `gngb.zip` (y las demás versiones que tengas) en la carpeta **`roms/`**. Da igual cómo se
llamen los zip y los ficheros de dentro: cada chip se reconoce por su CRC. Para compilar el juego
tienen que estar **en zip**; solo el [motor](#paquete-del-motor) lee también 7z.

```bash
cp ~/Descargas/gngb.zip roms/
```

> [!IMPORTANT]
> **`gngb.zip` es imprescindible**; lo demás es opcional. La [guía de ROMs](../roms/README.es.md)
> explica las 14 versiones y qué ficheros necesita cada una.

### 4. Compila

```bash
make -j$(nproc)
```

Este paso reconoce tus ROMs, traduce el código del juego a C y lo compila. La primera vez tarda
entre medio minuto y unos minutos, según el equipo y las versiones que hayas puesto. Después solo
se recompila lo que cambie: si más adelante añades ROMs, vuelve a ejecutar `make`.

### 5. Juega

```bash
./build/gng
```

Al arrancar, la placa pasa unos segundos comprobando su memoria (igual que la recreativa); mientras
tanto verás la pantalla de carga. El [manual de uso](MANUAL.es.md) explica los controles y el menú.

### 6. Instálalo (opcional)

Sirve para tener el juego en el menú de aplicaciones como cualquier otro programa y poder borrar la
carpeta del proyecto:

```bash
./instalar.sh        # o: make install
```

El asistente hace dos preguntas:

1. **Para quién:** solo para ti (en `~/.local`, sin contraseña) o para todos los usuarios del equipo
   (en `/usr/local`, con `sudo`).
2. **Pantalla de carga personalizada:** la ruta de una imagen PNG, o Intro para ninguna (ver
   [el manual](MANUAL.es.md#pantalla-de-carga-personalizada)).

Copia el ejecutable (`gng-recomp`) y los datos de las versiones que hayas compilado, y añade
**«Ghosts'n Goblins (recomp)»** a la sección Juegos del menú, con su icono. A partir de ahí ya no
hacen falta ni las ROMs ni la carpeta del proyecto. Después de recompilar, vuelve a ejecutar
`./instalar.sh` para actualizar la copia instalada.

Para desinstalar: `make uninstall`, o el `desinstalar.sh` que te indica el asistente. Tu
configuración y tus puntuaciones se conservan.

> [!CAUTION]
> Lo instalado lleva dentro el código y los gráficos del juego, sacados de tus ROMs. Es para tu uso
> y **no se puede compartir**: quien quiera jugar, que lo compile con sus propias ROMs.

<a id="windows"></a>
## 🪟 Windows

En Windows el juego se compila con **MSYS2**, un entorno gratuito que trae las mismas herramientas
que en Linux (gcc, make, Python). Por eso los pasos son casi los mismos.

1. **Instala MSYS2** desde <https://www.msys2.org>. La carpeta por defecto, `C:\msys64`, vale.
2. **Abre la terminal «MSYS2 MINGW64»** desde el menú Inicio (esa, no las otras: es la que compila
   programas de Windows de 64 bits) e instala lo necesario:
   ```bash
   pacman -S --needed git make mingw-w64-x86_64-gcc mingw-w64-x86_64-python \
       mingw-w64-x86_64-python-numpy mingw-w64-x86_64-python-pillow mingw-w64-x86_64-SDL2
   ```
3. **Descarga el proyecto:**
   ```bash
   cd ~
   git clone https://github.com/patxetes/gng-recomp.git
   cd gng-recomp
   ```
   Queda en `C:\msys64\home\<tu usuario>\gng-recomp`.
4. **Copia tus ROMs** en su carpeta **`roms`** con el Explorador de archivos, en esa ruta.
5. **Compila y juega:**
   ```bash
   make -j$(nproc)
   ./build/gng.exe
   ```
   Se crea `build\gng.exe` con `SDL2.dll` al lado.
6. **Instálalo (opcional):** haz doble clic en **`instalar.bat`**, en la carpeta del proyecto.
   - Lo instala solo para tu usuario, sin permisos de administrador, en
     `%LOCALAPPDATA%\Programs\gng-recomp`.
   - Añade **«Ghosts'n Goblins (recomp)»** al menú Inicio (y al escritorio si quieres).
   - Lo registra en **Configuración > Aplicaciones > Aplicaciones instaladas**, desde donde se
     desinstala.
   - También puede poner una pantalla de carga personalizada.

   Vuelve a ejecutarlo después de recompilar para actualizar la copia instalada.

En Windows, la configuración, las puntuaciones, los logros, los estados guardados, las grabaciones y la
pantalla de carga personalizada se guardan en `%APPDATA%\gng-recomp`.

<a id="macos"></a>
## 🍎 macOS

> [!WARNING]
> **Todavía no se ha probado en un Mac de verdad.** El port no tiene nada propio de Linux o
> Windows, así que los mismos pasos deberían funcionar (Apple Silicon o Intel). Si algo falla, abre
> una issue.

1. **Instala las herramientas de línea de comandos de Apple** (compilador, make, git). En la
   Terminal:
   ```bash
   xcode-select --install
   ```
2. **Instala Homebrew** desde <https://brew.sh> y, con él, lo demás:
   ```bash
   brew install sdl2 python numpy pillow
   ```
3. **Descarga el proyecto** y copia tus ROMs en su carpeta **`roms`**:
   ```bash
   git clone https://github.com/patxetes/gng-recomp.git
   cd gng-recomp
   ```
4. **Compila y juega:**
   ```bash
   make -j$(sysctl -n hw.ncpu)
   ./build/gng
   ```

En macOS no hay instalador: se juega desde la carpeta del proyecto con `./build/gng`. La
configuración y lo demás van a `~/.config/gng-recomp`, como en Linux.

<a id="paquete-del-motor"></a>
## ⚙️ Paquete del motor

Es el port sin el juego. Lleva dentro un pequeño compilador de C, así que construye el juego con tus
ROMs la primera vez que lo abres, sin instalar nada.

> [!NOTE]
> Hay paquetes para **Linux x64** (los PC normales), **Linux ARM64** (probado en una consola portátil con
> ArmadaOS) y **Windows x64**. Si algo falla en tu sistema, abre una issue.

1. **Descarga** `gng-recomp-<versión>-Linux-x64.tar.gz` (o `-Linux-arm64`) de la
   [página de releases](https://github.com/patxetes/gng-recomp/releases) y descomprímelo:
   ```bash
   tar xf gng-recomp-*-Linux-x64.tar.gz
   cd gng-recomp-*-Linux-x64
   ```
2. **Copia tus ROMs, en zip o 7z,** en su carpeta **`roms`**, sin descomprimirlas (para 7z hace falta
   la versión 2026.12.22-3 o posterior). Vale cualquier set completo; los parciales («split»)
   necesitan también el set padre.
3. **Juega:**
   ```bash
   ./gng
   ```
   El primer arranque tarda un poco más, porque compila el juego.

En **Windows** es igual con `gng-recomp-<versión>-Windows-x64.zip`: descomprímelo, deja tus ROMs en `roms`
y abre `gng.exe`. Puede que Windows avise de que no conoce el programa, porque no está firmado:
**Más información > Ejecutar de todas formas**.

| Conviene saber | |
|---|---|
| 💿 **Más versiones** | Deja más sets en `roms` y vuelve a abrirlo: aparecen en el menú. Cada versión se compila la primera vez que la eliges |
| 🗑️ **Las ROMs** | Solo hacen falta una vez. Después del primer arranque con ellas, puedes borrarlas |
| 📁 **Todo en una carpeta** | El paquete trae `portable.txt`, así que la configuración, las puntuaciones y el juego compilado se quedan en esa carpeta. Borra ese fichero antes del primer arranque para usar las [carpetas habituales](#donde-se-guarda) |
| 📋 **Requisitos** | Windows 10 o posterior, o Linux con glibc 2.34 o posterior (Ubuntu 22.04, Fedora 35 o más nuevos). SDL2 va incluido |
| 💾 **Espacio** | Unos 50 MB por cada programa distinto al que juegues (70 MB en ARM64) |

> [!CAUTION]
> El motor se puede compartir, pero **cuando ha preparado tus ROMs, su carpeta `data` lleva dentro el
> juego**. No compartas una carpeta que ya hayas usado.

<a id="recomp-launcher"></a>
### 🕹️ Con Recomp Launcher

El paquete también funciona con [Recomp Launcher](https://recomplauncher.com): te pide tu set de ROMs,
construye el juego y enseña sus ajustes principales en la página del juego.

1. **Instálalo** desde [su página del catálogo](https://recomplauncher.com/game/gng-recomp) o buscándolo
   en el launcher.
2. **Elige tu set** (zip o 7z). Si tienes `gngb`, es el mejor para empezar: está completo.
3. **Otro set, si quieres:** el paso siguiente es opcional. Sirve para añadir otra versión o, si el
   primero es parcial («split»), el `gngb` o `gng` que necesita.
4. Termina la preparación y pulsa **Play**.

Todo se guarda en la carpeta `recompdata`, dentro de la del juego. Para añadir más versiones, pulsa
**Add More Versions** en la página del juego y deja sus ficheros en la carpeta que se abre. Si el
launcher está en modo Big Picture, el juego arranca a pantalla completa.

- **Sets parciales:** si ya diste el padre (`gngb` o `gng`), basta con añadir el parcial. Si faltan chips,
  sale un aviso al empezar el juego.
- **Logros:** con tu cuenta del launcher iniciada, los enseña él
  ([cómo funcionan](MANUAL.es.md#logros-launcher)).
- **Portada:** haz clic derecho en el juego, en la Biblioteca, y elige **Editar nombre e imágenes…**
- **Idioma:** los nombres de los ajustes salen en inglés en el launcher, que no admite traducciones de
  esos textos. El menú del propio juego sí está en tu idioma.

Para compilar tú el motor, mira la [documentación de desarrollo](DEVELOPMENT.es.md#motor).

<a id="donde-se-guarda"></a>
## 📁 Dónde se guarda cada cosa

En Linux y macOS, todo lo tuyo va en `~/.config/gng-recomp`; en Windows, en `%APPDATA%\gng-recomp`.

| Qué | Dónde (dentro de esa carpeta) |
|---|---|
| ⚙️ Configuración | `gng.cfg` |
| 🏆 Histórico de puntuaciones | `puntuaciones.txt` |
| 🏅 Logros y récords | `logros.txt` |
| 💾 Estados guardados (modo depuración) | `estado_<versión>.sav` (ranura 0) y `estado_<versión>_<ranura>.sav` |
| ⏺️ Grabaciones | `grabaciones/` |
| 📸 Capturas de pantalla | `capturas/` |
| 🎬 Vídeos exportados | `videos/` |
| ⏳ Pantalla de carga personalizada | `pantalla_carga.png` |

Los datos del juego instalado van aparte: `~/.local/share/gng-recomp/` (o
`/usr/local/share/gng-recomp/` si lo instalaste para todos). El motor sin `portable.txt` también usa
`~/.local/share/gng-recomp/` (`%LOCALAPPDATA%\gng-recomp` en Windows): `data/` para los datos del juego
y `data/code/` para el código compilado. Puedes borrar `data/code/` cuando quieras; se vuelve a hacer
cuando haga falta.

<a id="modo-portable"></a>
### 🎒 Modo portable

Si quieres tenerlo todo en una sola carpeta (por ejemplo, para llevarlo en un USB), crea un fichero
vacío llamado **`portable.txt`** junto al ejecutable (`gng` o `gng.exe`). Con él, la configuración,
las puntuaciones, los logros, los estados, las grabaciones, las capturas y los vídeos se guardan en esa misma
carpeta en vez de en las de arriba. Al arrancar, la terminal dice qué fichero de configuración usa.

> [!TIP]
> Para llevarte el juego compilado, copia la carpeta `build/` entera (el ejecutable y su carpeta
> `data`), copia dentro la carpeta `lang/` del proyecto (si no, el menú solo sale en inglés) y crea
> el `portable.txt`. Recuerda que lleva dentro el juego: es solo para ti.

<a id="problemas"></a>
## 🆘 Si algo no funciona

| Síntoma | Qué pasa y qué hacer |
|---|---|
| **«.../maincpu.bin is missing»** | No se han preparado los datos de las ROMs. Comprueba que `gngb.zip` está en `roms/` y vuelve a ejecutar `make -j$(nproc)` |
| **«Falta el juego»** (motor) | Todavía no hay ROMs preparadas. Copia tu zip o 7z en la carpeta que dice el aviso y vuelve a abrir el programa. Si ya había un fichero, el aviso dice también qué le pasa |
| **«...contraseña o un método de compresión que no se puede leer»** (motor) | Descomprime el fichero y vuelve a guardarlo como zip o 7z normal, sin contraseña. En 7z se leen LZMA, LZMA2 y PPMd; en zip, Deflate |
| **A un set «le faltan N chips»** (motor) | Es un set parcial: añade también su set padre (`gngb` o `gng`). Solo hace falta una vez: el motor guarda los chips |
| **`make` no encuentra `SDL.h` o `sdl2-config`** | Falta SDL2 del paso 1 |
| **Error de Python con `numpy` o `PIL`** | Faltan esos paquetes del paso 1 |
| **Una versión no aparece en el menú** | Su zip no está en `roms/` o le faltan chips. Algunos sets de MAME (los «split») necesitan también el zip de la versión de la que dependen; ver la [guía de ROMs](../roms/README.es.md) |
| **No hay sonido** | Mira que no esté en silencio (tecla M) y el volumen en Tab > SISTEMA > SONIDO |
| **El mando no responde** | Conéctalo antes de arrancar, o desconéctalo y vuelve a conectarlo; su nombre sale en la terminal al detectarlo |

> [!TIP]
> Al arrancar, el programa escribe en la terminal su versión, el fichero de configuración que usa,
> la versión del juego y los mandos detectados. Si pides ayuda, copia esas líneas.

---

<div align="center">
<sub>[🏠 README](../README.es.md) · **🚀 Instalación** · [🎮 Manual](MANUAL.es.md) · [💾 ROMs](../roms/README.es.md) · [🛠️ Desarrollo](DEVELOPMENT.es.md) · [🔌 Hardware](HARDWARE.es.md)</sub>
</div>
