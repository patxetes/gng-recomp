#!/usr/bin/env bash
# trace_mame.sh - Juega en MAME mientras se registra cada instrucción que ejecuta
# la CPU principal. Las líneas repetidas se descartan sobre la marcha, así que el
# fichero final es pequeño. Si ya existe una traza, la nueva se SUMA a la anterior.
#
#   tools/trace_mame.sh            (desde la raíz del proyecto)
#
# Resultado: out/trace_unique.log
set -u
cd "$(dirname "$0")/.."
mkdir -p out
touch out/trace_unique.log
rm -f out/trace.fifo
mkfifo out/trace.fifo

awk '!visto[$0]++' out/trace_unique.log out/trace.fifo > out/trace_unique.new &
AWK_PID=$!

mame gngb -rompath roms -plugins -noplugin data -debug -debugscript mame/trace.cmd "$@"

# Si MAME no llegó a abrir la traza, desbloqueamos awk
timeout 2 sh -c ': > out/trace.fifo' 2>/dev/null
wait "$AWK_PID"
mv out/trace_unique.new out/trace_unique.log
rm -f out/trace.fifo
echo "Traza: $(wc -l < out/trace_unique.log) líneas distintas en out/trace_unique.log"
