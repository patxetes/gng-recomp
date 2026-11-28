# Compilación del port. Uso:  make            (genera el código y compila)
#                             make clean
CC      ?= gcc
CFLAGS  ?= -O1 -g -Wall -Wno-unused-label -Wno-unused-but-set-variable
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
