# Compilación del port. Uso:  make            (genera el código y compila build/gng y build/gng_headless)
#                             make clean
CC      ?= gcc
CFLAGS  ?= -O0 -g0 -Wall -Wno-unused-label -Wno-unused-but-set-variable
# -O0 compila ~5 veces más rápido y el juego sigue yendo cientos de veces más rápido de lo necesario
ROM     ?= roms/gngb.zip
TRACE   := $(wildcard out/trace_unique.log)

SDL_CFLAGS := $(shell sdl2-config --cflags 2>/dev/null)
SDL_LIBS   := $(shell sdl2-config --libs 2>/dev/null)

all: build/gng build/gng_headless

build/gng_code.c: tools/recomp.py tools/dis_main.py tools/m6809.py $(ROM) $(TRACE)
	python3 tools/recomp.py $(ROM) $(TRACE)

build/gng_headless: build/gng_code.o src/runtime.c src/video.c src/main_headless.c src/*.h
	$(CC) $(CFLAGS) -Isrc -o $@ build/gng_code.o src/runtime.c src/video.c src/main_headless.c

# El código generado se compila una sola vez (es lo lento) y lo comparten los dos programas
build/gng_code.o: build/gng_code.c src/cpu.h src/runtime.h
	$(CC) $(CFLAGS) -Isrc -c -o $@ build/gng_code.c

build/gng: build/gng_code.o src/runtime.c src/video.c src/main_sdl.c src/*.h
	$(CC) $(CFLAGS) -Isrc $(SDL_CFLAGS) -o $@ build/gng_code.o src/runtime.c src/video.c src/main_sdl.c $(SDL_LIBS)

clean:
	rm -rf build

.PHONY: all clean
