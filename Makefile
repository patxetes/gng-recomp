# Compilación del port.
#   make -j$(nproc)     prepara las versiones que haya en roms/ y compila
#                       build/gng y build/gng_headless
#   make clean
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

COMMON  := src/runtime.c src/video.c src/sound.c src/z80.c src/ym2203.c src/debug.c src/version.c src/transfer.c src/lang.c

all: build/gng build/gng_headless

# Genera datos, código y build/versions.mk (que define GEN_O). El script solo
# reescribe lo que cambia, así que make no recompila lo que no hace falta.
build/versions.mk: $(TOOLS) $(ROMS) $(TRACE)
	@mkdir -p build
	python3 tools/build_versions.py roms $(TRACE)
	@touch $@

-include build/versions.mk

$(GEN_O:.o=.c): build/versions.mk

build/%.o: build/%.c src/cpu.h src/runtime.h src/version.h
	$(CC) $(CFLAGS) -Isrc -c -o $@ $<

build/gng_headless: $(GEN_O) $(COMMON) src/main_headless.c src/*.h src/*.def
	$(CC) $(CFLAGS) -Isrc -o $@ $(GEN_O) $(COMMON) src/main_headless.c -lm

build/gng: $(GEN_O) $(COMMON) src/config.c src/menu.c src/input.c src/scores.c src/png.c src/loading.c src/crt.c src/main_sdl.c src/*.h src/*.def
	$(CC) $(CFLAGS) -Isrc $(SDL_CFLAGS) -o $@ $(GEN_O) $(COMMON) src/config.c src/menu.c src/input.c src/scores.c src/png.c src/loading.c src/crt.c src/main_sdl.c $(SDL_LIBS) -lm -lpthread

clean:
	rm -rf build

# Instalar el juego ya compilado (asistente) / desinstalarlo
install: build/gng
	./instalar.sh

uninstall:
	@if [ -x "$$HOME/.local/share/gng-recomp/desinstalar.sh" ]; then "$$HOME/.local/share/gng-recomp/desinstalar.sh"; \
	elif [ -x /usr/local/share/gng-recomp/desinstalar.sh ]; then /usr/local/share/gng-recomp/desinstalar.sh; \
	else echo "gng-recomp no está instalado"; fi

.PHONY: all clean install uninstall
