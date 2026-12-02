#!/usr/bin/env bash
# prueba_compilacion.sh - Compila el proyecto desde cero en una copia limpia y
# comprueba que funciona: dependencias, compilación, prueba de RAM contra MAME
# e instalación. Es lo que hace tools/probar_distros.sh dentro de cada
# contenedor, pero también se puede usar a mano:
#
#     tools/prueba_compilacion.sh [carpeta_del_proyecto] [carpeta_de_trabajo]
#
# La copia se hace como la haría un 'git clone': sin build/, out/ ni ROMs (las
# ROMs se copian aparte de roms/). No toca la carpeta del proyecto.
set -uo pipefail

src="$(cd "${1:-$(dirname "$0")/..}" && pwd)"
work="${2:-$(mktemp -d /tmp/gng-prueba.XXXXXX)}"
fails=0
ok()   { printf 'RESULTADO OK    %s\n' "$*"; }
bad()  { printf 'RESULTADO FALLO %s\n' "$*"; fails=$((fails + 1)); }
info() { printf '\n== %s\n' "$*"; }

info "Sistema"
. /etc/os-release 2>/dev/null && echo "${PRETTY_NAME:-desconocido}"
echo "gcc:    $(cc --version 2>/dev/null | head -1)"
echo "python: $(python3 --version 2>&1)"
echo "SDL2:   $(sdl2-config --version 2>/dev/null || echo 'no encontrado')"

info "Dependencias (las del README)"
deps_ok=1
for c in cc make python3 git; do
    command -v "$c" >/dev/null || { echo "falta el programa: $c"; deps_ok=0; }
done
python3 -c 'import numpy' 2>/dev/null || { echo "falta el módulo de Python: numpy"; deps_ok=0; }
python3 -c 'import PIL' 2>/dev/null || { echo "falta el módulo de Python: PIL (Pillow)"; deps_ok=0; }
command -v sdl2-config >/dev/null || { echo "falta SDL2 para compilar (sdl2-config)"; deps_ok=0; }
[[ $deps_ok == 1 ]] && ok "dependencias" || bad "dependencias"

info "Copia limpia en $work/gng-recomp"
mkdir -p "$work/gng-recomp"
(cd "$src" && tar cf - --exclude=./build --exclude=./out --exclude=./roms \
    --exclude='__pycache__' --exclude=./.git .) | (cd "$work/gng-recomp" && tar xf -)
mkdir -p "$work/gng-recomp/roms" "$work/gng-recomp/out"
cp "$src"/roms/*.zip "$work/gng-recomp/roms/" 2>/dev/null
nroms=$(ls "$work/gng-recomp/roms/"*.zip 2>/dev/null | wc -l)
echo "ROMs: $nroms"
[[ $nroms -gt 0 ]] || bad "no hay ROMs en $src/roms"
cd "$work/gng-recomp"

info "Compilación"
t0=$(date +%s)
if make -k -j"$(nproc)" > "$work/make.log" 2>&1; then
    ok "compilación ($(( $(date +%s) - t0 )) s)"
else
    tail -30 "$work/make.log"
    bad "compilación (registro completo: $work/make.log)"
fi
warnings=$(grep -c 'warning' "$work/make.log" || true)
if [[ $warnings -gt 0 ]]; then
    grep -B2 -A6 'warning' "$work/make.log" | head -60
    bad "avisos del compilador: $warnings"
else
    ok "sin avisos del compilador"
fi
[[ -x build/gng ]] && ok "build/gng" || bad "no se ha generado build/gng"

info "Prueba de RAM contra MAME"
if [[ ! -x build/gng_headless ]]; then
    bad "no se ha generado build/gng_headless"
elif [[ -f "$src/out/ram_mame.bin" ]]; then
    ./build/gng_headless --ramframes 1289 1309 out/ram_port.bin tests/partida.txt > /dev/null 2>&1
    res=$(python3 tools/compare_ram_frames.py "$src/out/ram_mame.bin" out/ram_port.bin 2>&1)
    echo "$res" | tail -3
    if echo "$res" | grep -q 'difiere\|distint\|Error\|error'; then bad "RAM distinta de MAME"
    elif echo "$res" | tail -1 | grep -q 'igual'; then ok "RAM idéntica a MAME"
    else bad "prueba de RAM: resultado inesperado"; fi
else
    echo "(no hay out/ram_mame.bin en el proyecto: se salta)"
fi

info "Instalación (en una carpeta personal de prueba)"
if [[ -x build/gng ]]; then
    h="$work/home"
    mkdir -p "$h"
    if HOME="$h" XDG_CONFIG_HOME= XDG_DATA_HOME= ./instalar.sh --usuario > "$work/instalar.log" 2>&1 &&
       [[ -x "$h/.local/bin/gng-recomp" && -f "$h/.local/share/gng-recomp/data/gngb/maincpu.bin" &&
          -f "$h/.local/share/applications/gng-recomp.desktop" ]]; then
        ok "instalación"
        if HOME="$h" "$h/.local/share/gng-recomp/desinstalar.sh" > /dev/null 2>&1 &&
           [[ ! -e "$h/.local/bin/gng-recomp" ]]; then ok "desinstalación"; else bad "desinstalación"; fi
    else
        tail -20 "$work/instalar.log"
        bad "instalación"
    fi
fi

info "Resumen"
if [[ $fails == 0 ]]; then echo "TODO BIEN"; else echo "$fails FALLO(S)"; fi
exit $(( fails > 0 ))
