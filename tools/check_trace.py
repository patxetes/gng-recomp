"""
check_trace.py - Compara nuestro decodificador 6809 con lo que MAME dice que
ejecutó (la traza de tools/trace_mame.sh). Es la prueba más fiable: solo usa
código real, nunca zonas de datos.

    python3 tools/check_trace.py roms/gngb.zip out/trace_unique.log
"""
import os
import re
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gng_rom import load_regions  # noqa: E402
from m6809 import decode, canon  # noqa: E402
from dis_main import Memory, NBANKS  # noqa: E402

PAT = re.compile(r"^\s*([0-9A-Fa-f]{4}):\s+(.+?)\s*$")


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        sys.exit(1)
    mem = Memory(load_regions(sys.argv[1])["maincpu"])
    ok = bad = ram = 0
    for line in open(sys.argv[2], errors="replace"):
        m = PAT.match(line)
        if not m:
            continue
        addr, text = int(m.group(1), 16), m.group(2)
        want = canon(text)
        if addr < 0x4000:
            ram += 1                       # código copiado a RAM (no está en la ROM tal cual)
            continue
        banks = [None] if addr >= 0x6000 else range(NBANKS)
        got = []
        for b in banks:
            ins = decode(lambda a: mem.read(a, b) or 0, addr)
            got.append(canon(ins.text()) if ins else "???")
        if want in got:
            ok += 1
        else:
            bad += 1
            if bad <= 25:
                print(f"  {addr:04x}: MAME '{text}'  ->  nuestro {sorted(set(got))}")
    print(f"\n{ok} instrucciones iguales a MAME, {bad} distintas ({ram} ejecutadas en RAM, no comparables)")


if __name__ == "__main__":
    main()
