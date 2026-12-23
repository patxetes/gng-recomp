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
ENG_LIBS := -ldl
RES     :=
ifeq ($(OS),Windows_NT)            # MSYS2 en Windows
EXE     := .exe
THREADS :=
ENG_LIBS :=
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
ENG_LIBS :=
SDL2_MINGW ?= /usr/x86_64-w64-mingw32
SDL_CFLAGS := -I$(SDL2_MINGW)/include/SDL2 -Dmain=SDL_main
SDL_LIBS   := -L$(SDL2_MINGW)/lib -lmingw32 -lSDL2main -lSDL2 -mwindows
endif
ifdef CONSOLE
SDL_LIBS   := $(filter-out -mwindows,$(SDL_LIBS)) -mconsole
endif
FRONT   := src/config.c src/menu.c src/input.c src/scores.c src/png.c src/loading.c src/main_sdl.c

COMMON  := src/runtime.c src/video.c src/sound.c src/z80.c src/ym2203.c src/debug.c src/achievements.c src/version.c src/transfer.c src/lang.c src/platform.c src/replay.c src/export.c src/crt.c src/png_write.c

# Achievements in RecompLauncher: off until they are announced. make RECOMP_ACH=1 to
# build them in (also with the scripts in packaging/, from the environment)
ACH_DIR  := third_party/recomp-achievements
ACH_SET  := off
ACH_FLAGS :=
ifeq ($(RECOMP_ACH),1)
ACH_SET  := on
ACH_FLAGS := -DGNG_RECOMP_ACH -I$(ACH_DIR)/include
ACH_SRC  := $(wildcard $(ACH_DIR)/src/*.c $(ACH_DIR)/cjson/*.c $(ACH_DIR)/rcheevos/src/runtime/*.c $(ACH_DIR)/rcheevos/src/util/*.c)
COMMON   += src/ach_launcher.c $(ACH_SRC:$(ACH_DIR)/%.c=$(OBJ)/ach/%.o)
endif
# changes when turning them on or off, so that make builds the programs again
ACH_STAMP := $(OBJ)/ach-$(ACH_SET).stamp

all: build/gng$(EXE) build/gng_headless$(EXE)

$(ACH_STAMP):
	@mkdir -p $(OBJ)
	@rm -f $(OBJ)/ach-on.stamp $(OBJ)/ach-off.stamp
	@touch $@

$(OBJ)/ach/%.o: $(ACH_DIR)/%.c
	@mkdir -p $(dir $@)
	$(CC) -O2 -w -DRC_DISABLE_LUA -I$(ACH_DIR)/include -I$(ACH_DIR)/cjson -I$(ACH_DIR)/rcheevos/include -I$(ACH_DIR)/rcheevos/src -c -o $@ $<

# Genera datos, código y build/versions.mk (que define GEN_O). El script solo
# reescribe lo que cambia, así que make no recompila lo que no hace falta.
build/versions.mk: $(TOOLS) $(ROMS) $(TRACE)
	@mkdir -p build
	python3 tools/build_versions.py roms $(TRACE)
	@touch $@

# The engine and the preparation step do not use the Python tools or need ROMs
NO_GAME := engine $(OBJ)/engine/% $(OBJ)/lzma/% $(OBJ)/ach/% build/gng_prepare%
ifneq ($(if $(MAKECMDGOALS),$(filter-out $(NO_GAME),$(MAKECMDGOALS)),all),)
-include build/versions.mk
endif

$(GEN_O:.o=.c): build/versions.mk

# objetos del código generado (en build/win/ si se compila para Windows desde Linux)
GEN_OBJ := $(patsubst build/%,$(OBJ)/%,$(GEN_O))

# Sin avisos (-w): es código generado, y con clang (macOS) el análisis de
# avisos de estas funciones enormes tarda minutos por fichero en vez de 1 s
$(OBJ)/%.o: build/%.c src/cpu.h src/runtime.h src/version.h
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -w -Isrc -c -o $@ $<

build/gng_headless$(EXE): $(GEN_OBJ) $(COMMON) $(ACH_STAMP) src/main_headless.c src/*.h src/*.def
	$(CC) $(CFLAGS) -Isrc -o $@ $(GEN_OBJ) $(ACH_FLAGS) $(COMMON) src/main_headless.c -lm

# Achievements against the real game: situations set up in its RAM, in every version
build/test_achievements$(EXE): $(GEN_OBJ) $(COMMON) $(ACH_STAMP) tests/achievements.c src/*.h src/*.def
	$(CC) $(CFLAGS) -Isrc -o $@ $(GEN_OBJ) $(ACH_FLAGS) $(COMMON) tests/achievements.c -lm

check-achievements: build/test_achievements$(EXE)
	@mkdir -p build/test_ach
	build/test_achievements$(EXE) build/test_ach
ifeq ($(RECOMP_ACH),1)
	python3 tests/achievements_link.py build/test_achievements$(EXE)
endif

build/gng$(EXE): $(GEN_OBJ) $(COMMON) $(ACH_STAMP) $(FRONT) $(RES) src/*.h src/*.def
	$(CC) $(CFLAGS) -Isrc $(SDL_CFLAGS) -o $@ $(GEN_OBJ) $(ACH_FLAGS) $(COMMON) $(FRONT) $(RES) $(SDL_LIBS) -lm $(THREADS)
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

build/win/gng.exe: $(GEN_OBJ) $(COMMON) $(ACH_STAMP) $(FRONT) $(RES) src/*.h src/*.def
	@mkdir -p build/win
	$(CC) $(CFLAGS) -Isrc $(SDL_CFLAGS) -o $@ $(GEN_OBJ) $(ACH_FLAGS) $(COMMON) $(FRONT) $(RES) $(SDL_LIBS) -lm -static-libgcc

# ---- Engine: the port with nothing of the game inside (src/engine/) ----
# It compiles the game code on the player's computer, with TinyCC as a library.
#   make engine                     build/engine/gng and build/engine/gng_headless
#   make engine TINYCC=/some/path   use a copy of TinyCC you already have
TCC_REV  := 3d75aa81765c1231b00a54249e3febb3619f0fb0
TINYCC   ?= build/tinycc
HOSTCC   ?= cc
ENG      := $(OBJ)/engine
ENG_SRC  := src/engine/engine.c $(filter-out src/prepare/main_prepare.c,$(wildcard src/prepare/*.c))
ENG_HDR  := $(wildcard src/*.h src/*.def src/engine/*.h src/prepare/*.h)
# what decides the generated code: if it changes, players' saved code is made again
ENG_SUM  := src/engine/engine.c src/engine/tcc/config.h src/prepare/recomp.c src/prepare/m6809.c src/prepare/m6809.h
ENG_FLAGS := -Wno-format-truncation -DGNG_ENGINE -Isrc -I$(ENG) -I$(TINYCC)

# 7z reader: the decoder of the LZMA SDK (third_party/lzma/README.md)
LZMA_SRC := $(wildcard third_party/lzma/*.c)
LZMA_O   := $(LZMA_SRC:third_party/lzma/%.c=$(OBJ)/lzma/%.o)

$(OBJ)/lzma/%.o: third_party/lzma/%.c $(wildcard third_party/lzma/*.h)
	@mkdir -p $(OBJ)/lzma
	$(CC) -O2 -w -DZ7_PPMD_SUPPORT -DZ7_EXTRACT_ONLY -c -o $@ $<

engine: $(ENG)/gng$(EXE) $(ENG)/gng_headless$(EXE)

build/tinycc/libtcc.c:
	rm -rf build/tinycc && mkdir -p build/tinycc
	cd build/tinycc && git init -q && git fetch -q --depth 1 https://github.com/TinyCC/tinycc $(TCC_REV) && git -c advice.detachedHead=false checkout -q FETCH_HEAD

$(ENG)/tcc/tccdefs_.h: $(TINYCC)/libtcc.c
	@mkdir -p $(ENG)/tcc
	$(HOSTCC) -DC2STR -o $(ENG)/tcc/c2str $(TINYCC)/conftest.c
	$(ENG)/tcc/c2str $(TINYCC)/include/tccdefs.h $@

$(ENG)/tcc/libtcc.o: $(TINYCC)/libtcc.c $(ENG)/tcc/tccdefs_.h src/engine/tcc/config.h
	$(CC) -O2 -w -Isrc/engine/tcc -I$(ENG)/tcc -I$(TINYCC) -DONE_SOURCE=1 -c -o $@ $(TINYCC)/libtcc.c

# cpu.h and runtime.h as text inside the engine, to compile the game code with them
$(ENG)/engine_gen.h: src/cpu.h src/runtime.h $(ENG_SUM) Makefile
	@mkdir -p $(ENG)
	@{ echo '/* Made by the Makefile */'; \
	   echo "#define ENGINE_TCC_REV \"$(TCC_REV)\""; \
	   echo "#define ENGINE_SOURCES_SUM \"$$(cat $(ENG_SUM) | tr -d '\r' | cksum | tr ' ' '-')\""; \
	   echo 'static const char engine_headers[] ='; \
	   cat src/cpu.h src/runtime.h | tr -d '\r' | sed -e '/^#include/d' -e 's/[\\"]/\\&/g' -e 's/.*/"&\\n"/'; \
	   echo ';'; } > $@

$(ENG)/gng_headless$(EXE): $(ENG_SRC) $(ENG)/engine_gen.h $(ENG)/tcc/libtcc.o $(LZMA_O) $(COMMON) $(ACH_STAMP) src/main_headless.c $(ENG_HDR)
	$(CC) $(CFLAGS) -O2 $(ENG_FLAGS) -o $@ $(ENG_SRC) $(ACH_FLAGS) $(COMMON) src/main_headless.c $(ENG)/tcc/libtcc.o $(LZMA_O) -lm $(ENG_LIBS) $(THREADS)

$(ENG)/gng$(EXE): $(ENG_SRC) src/engine/setup.c $(ENG)/engine_gen.h $(ENG)/tcc/libtcc.o $(LZMA_O) $(COMMON) $(ACH_STAMP) $(FRONT) $(RES) $(ENG_HDR)
	$(CC) $(CFLAGS) -O2 $(ENG_FLAGS) $(SDL_CFLAGS) -o $@ $(ENG_SRC) src/engine/setup.c $(ACH_FLAGS) $(COMMON) $(FRONT) $(RES) $(ENG)/tcc/libtcc.o $(LZMA_O) $(SDL_LIBS) -lm $(ENG_LIBS) $(THREADS)

# Preparation step in C (src/prepare/): the same as tools/build_versions.py, with no
# Python. 'make' does not need it yet; check-prepare compares both, byte for byte
PREPARE := $(filter-out src/prepare/main_prepare.c,$(wildcard src/prepare/*.c))

build/gng_prepare$(EXE): $(PREPARE) src/prepare/main_prepare.c $(wildcard src/prepare/*.h) src/platform.c src/platform.h src/version.h $(LZMA_O)
	@mkdir -p build
	$(CC) $(CFLAGS) -O1 -Isrc -o $@ $(PREPARE) src/prepare/main_prepare.c src/platform.c $(LZMA_O) $(THREADS)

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

.PHONY: all clean engine check-prepare check-achievements install uninstall win
