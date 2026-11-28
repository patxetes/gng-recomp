# Compilación del port. Uso:  make            (genera el código y compila)
#                             make clean
CC      ?= gcc
CFLAGS  ?= -O0 -g0 -Wall -Wno-unused-label -Wno-unused-but-set-variable
# -O0 compila ~5 veces más rápido y el juego sigue yendo cientos de veces más rápido de lo necesario
ROM     ?= roms/gngb.zip
TRACE   := $(wildcard out/trace_unique.log)

all: build/gng_headless

build/gng_code.c: tools/recomp.py tools/dis_main.py tools/m6809.py $(ROM) $(TRACE)
	python3 tools/recomp.py $(ROM) $(TRACE)

build/gng_headless: build/gng_code.c src/runtime.c src/main_headless.c src/cpu.h src/runtime.h
	$(CC) $(CFLAGS) -Isrc -o $@ build/gng_code.c src/runtime.c src/main_headless.c

clean:
	rm -rf build

.PHONY: all clean
