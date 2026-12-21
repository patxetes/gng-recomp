# Compilación del port.
#   make -j$(nproc)     prepara las versiones que haya en roms/ y compila
#                       build/gng y build/gng_headless
#   make clean
#
# Windows:
#   - En Windows, con MSYS2 (terminal MINGW64): igual, make -j$(nproc) -> build/gng.exe
#   - Desde Linux (compilador cruzado mingw-w64 + SDL2 para mingw):
#       make win SDL2_MINGW=/ruta/SDL2-2.x/x86_64-w64-mingw32
#     -> build/win/gng.exe y build/win/SDL2.dll (se prueba con wine)
#   CONSOLE=1 deja la ventana de consola (para ver los mensajes)
#
# Versiones: tools/versions.py. Basta con dejar sus zip en roms/ (da igual el
# nombre: los chips se reconocen por su CRC). Cada versión con un programa
# distinto añade unos segundos de compilación.
CC      ?= gcc
CFLAGS  ?= -O0 -g0 -Wall -Wno-unused-label -Wno-unused-but-set-variable
# -O0 compila mucho más rápido y el juego sigue yendo cientos de veces más rápido de lo necesario
ROMS    := $(wildcard roms/*.zip)
TRACE   := $(wildcard out/trace_unique.log)
TOOLS   := tools/build_versions.py tools/versions.py tools/recomp.py tools/dis_main.py \
           tools/m6809.py tools/extract_gfx.py tools/gng_rom.py

SDL_CFLAGS := $(shell sdl2-config --cflags 2>/dev/null)
SDL_LIBS   := $(shell sdl2-config --libs 2>/dev/null)
EXE     :=
OBJ     := build
THREADS := -lpthread
RES     :=
ifeq ($(OS),Windows_NT)            # MSYS2 en Windows
EXE     := .exe
THREADS :=
WINDRES := windres
RES     := build/gng_res.o
SDL_DLL := $(shell sdl2-config --prefix 2>/dev/null)/bin/SDL2.dll
endif
ifdef WIN                          # compilación cruzada desde Linux
CC      := x86_64-w64-mingw32-gcc
WINDRES := x86_64-w64-mingw32-windres
RES     := build/win/gng_res.o
EXE     := .exe
OBJ     := build/win
THREADS :=
SDL2_MINGW ?= /usr/x86_64-w64-mingw32
SDL_CFLAGS := -I$(SDL2_MINGW)/include/SDL2 -Dmain=SDL_main
SDL_LIBS   := -L$(SDL2_MINGW)/lib -lmingw32 -lSDL2main -lSDL2 -mwindows
endif
ifdef CONSOLE
SDL_LIBS   := $(filter-out -mwindows,$(SDL_LIBS)) -mconsole
endif
FRONT   := src/config.c src/menu.c src/input.c src/scores.c src/png.c src/loading.c src/main_sdl.c

COMMON  := src/runtime.c src/video.c src/sound.c src/z80.c src/ym2203.c src/debug.c src/version.c src/transfer.c src/lang.c src/platform.c src/replay.c src/export.c src/crt.c src/png_write.c

all: build/gng$(EXE) build/gng_headless$(EXE)

# Genera datos, código y build/versions.mk (que define GEN_O). El script solo
# reescribe lo que cambia, así que make no recompila lo que no hace falta.
build/versions.mk: $(TOOLS) $(ROMS) $(TRACE)
	@mkdir -p build
	python3 tools/build_versions.py roms $(TRACE)
	@touch $@

-include build/versions.mk

$(GEN_O:.o=.c): build/versions.mk

# objetos del código generado (en build/win/ si se compila para Windows desde Linux)
GEN_OBJ := $(patsubst build/%,$(OBJ)/%,$(GEN_O))

# Sin avisos (-w): es código generado, y con clang (macOS) el análisis de
# avisos de estas funciones enormes tarda minutos por fichero en vez de 1 s
$(OBJ)/%.o: build/%.c src/cpu.h src/runtime.h src/version.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -w -Isrc -c -o $@ $<

build/gng_headless$(EXE): $(GEN_OBJ) $(COMMON) src/main_headless.c src/*.h src/*.def
	$(CC) $(CFLAGS) -Isrc -o $@ $(GEN_OBJ) $(COMMON) src/main_headless.c -lm

build/gng$(EXE): $(GEN_OBJ) $(COMMON) $(FRONT) $(RES) src/*.h src/*.def
	$(CC) $(CFLAGS) -Isrc $(SDL_CFLAGS) -o $@ $(GEN_OBJ) $(COMMON) $(FRONT) $(RES) $(SDL_LIBS) -lm $(THREADS)
ifeq ($(OS),Windows_NT)
	@cp -f "$(SDL_DLL)" build/ 2>/dev/null || echo "Aviso: copia SDL2.dll junto a build/gng.exe"
endif

# icono del ejecutable de Windows
$(RES): src/gng.rc tools/gng-recomp.ico
	@mkdir -p $(dir $@)
	$(WINDRES) src/gng.rc -O coff -o $@

# Windows desde Linux: make win SDL2_MINGW=/ruta/x86_64-w64-mingw32
win:
	@$(MAKE) --no-print-directory build/versions.mk
	@$(MAKE) --no-print-directory WIN=1 build/win/gng.exe
	@cp -f $(SDL2_MINGW)/bin/SDL2.dll build/win/ 2>/dev/null || echo "Aviso: no encuentro SDL2.dll en $(SDL2_MINGW)/bin"
	@echo "Listo: build/win/gng.exe (pruébalo desde la raíz del proyecto: wine build/win/gng.exe)"

build/win/gng.exe: $(GEN_OBJ) $(COMMON) $(FRONT) $(RES) src/*.h src/*.def
	@mkdir -p build/win
	$(CC) $(CFLAGS) -Isrc $(SDL_CFLAGS) -o $@ $(GEN_OBJ) $(COMMON) $(FRONT) $(RES) $(SDL_LIBS) -lm -static-libgcc

# Preparation step in C (src/prepare/): the same as tools/build_versions.py, with no
# Python. 'make' does not need it yet; check-prepare compares both, byte for byte
PREPARE := $(filter-out src/prepare/main_prepare.c,$(wildcard src/prepare/*.c))

build/gng_prepare$(EXE): $(PREPARE) src/prepare/main_prepare.c $(wildcard src/prepare/*.h) src/platform.c src/platform.h src/version.h
	@mkdir -p build
	$(CC) $(CFLAGS) -O1 -Isrc -o $@ $(PREPARE) src/prepare/main_prepare.c src/platform.c $(THREADS)

check-prepare: build/gng_prepare$(EXE)
	python3 tools/check_prepare.py build/gng_prepare$(EXE) roms

clean:
	rm -rf build

# Instalar el juego ya compilado (asistente) / desinstalarlo.
# En Windows: instalar.bat (o instalar.ps1)
install: build/gng$(EXE)
ifeq ($(OS),Windows_NT)
	powershell -ExecutionPolicy Bypass -File instalar.ps1
else
	./instalar.sh
endif

uninstall:
	@if [ -x "$$HOME/.local/share/gng-recomp/desinstalar.sh" ]; then "$$HOME/.local/share/gng-recomp/desinstalar.sh"; \
	elif [ -x /usr/local/share/gng-recomp/desinstalar.sh ]; then /usr/local/share/gng-recomp/desinstalar.sh; \
	else echo "gng-recomp no está instalado"; fi

.PHONY: all clean check-prepare install uninstall win
