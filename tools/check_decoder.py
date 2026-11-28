"""
check_decoder.py - Comprueba nuestro decodificador 6809 (m6809.py) contra
'unidasm', el desensamblador de MAME.

Desensamblamos los mismos bytes "a lo bruto" (de principio a fin, sin
distinguir código de datos) con los dos programas. Como así también se
"decodifican" las zonas de datos, aparecen opcodes no documentados del 6809
que unidasm acepta (xnc, xdeca, xhcf...) y nosotros no: eso NO es un fallo,
porque el código real nunca los usa. Solo contamos como fallo una
instrucción que nosotros damos por válida y unidasm decodifica distinta.

La prueba definitiva es tools/check_trace.py (compara con código ejecutado).

    python3 tools/check_decoder.py roms/gngb.zip
"""
import os
import re
import subprocess
import sys
import tempfile

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gng_rom import load_regions  # noqa: E402
from m6809 import decode  # noqa: E402
from dis_main import norm_mnem  # noqa: E402

HEX2 = re.compile(r"^[0-9a-fA-F]{2}$")


def run_unidasm(data, base):
    with tempfile.NamedTemporaryFile(suffix=".bin", delete=False) as f:
        f.write(data)
        path = f.name
    try:
        out = subprocess.run(["unidasm", path, "-arch", "m6809", "-basepc", f"{base:x}"],
                             capture_output=True, text=True, check=True).stdout
    finally:
        os.unlink(path)
    rows = []
    for line in out.splitlines():
        if ":" not in line:
            continue
        addr_s, rest = line.split(":", 1)
        try:
            addr = int(addr_s.strip(), 16)
        except ValueError:
            continue
        toks = rest.split()
        while toks and HEX2.match(toks[0]):   # saltar los bytes en crudo
            toks.pop(0)
        rows.append((addr, toks[0].lower() if toks else "?"))
    result = {}
    for i, (addr, mnem) in enumerate(rows):
        size = rows[i + 1][0] - addr if i + 1 < len(rows) else None
        result[addr] = (size, mnem)
    return result


def check(name, data, base):
    ref = run_unidasm(data, base)
    ok = bad = undoc = 0
    shown = 0
    a = base
    end = base + len(data)
    while a < end - 4:
        ins = decode(lambda x: data[x - base] if x - base < len(data) else 0, a)
        size, mnem = (ins.size, norm_mnem(ins.mnem)) if ins else (1, "illegal")
        r = ref.get(a)
        if r is None:
            print(f"  {a:04x}: unidasm no tiene instrucción aquí (desincronizados)")
            return ok, bad + 1
        rsize, rmnem = r
        rmnem = norm_mnem(rmnem)
        same_size = rsize is None or rsize == size
        same_mnem = rmnem == mnem or (ins is None and not rmnem.isalpha()) or \
            (ins is None and rmnem in ("illegal", "?", "???", "db", "fcb"))
        if same_size and same_mnem:
            ok += 1
        elif ins is None:
            undoc += 1          # unidasm acepta un opcode no documentado: ignorado
            size = rsize or 1
        else:
            bad += 1
            if shown < 15:
                raw = " ".join(f"{data[a - base + i]:02x}" for i in range(max(size, rsize or 1)))
                print(f"  {a:04x}: [{raw}] nuestro: {mnem} ({size})   unidasm: {rmnem} ({rsize})")
                shown += 1
            if rsize and rsize != size:   # resincronizar siguiendo a unidasm
                size = rsize
        a += size
    print(f"{name}: {ok} iguales, {bad} diferencias, {undoc} opcodes no documentados (ignorados)")
    return ok, bad


def main():
    if len(sys.argv) != 2:
        print(__doc__)
        sys.exit(1)
    rom = load_regions(sys.argv[1])["maincpu"]
    total_bad = 0
    total_bad += check("ROM fija 6000-ffff", rom[0x6000:0x10000], 0x6000)[1]
    for bank in range(4):
        total_bad += check(f"banco {bank}", rom[0x10000 + bank * 0x2000:0x12000 + bank * 0x2000],
                           0x4000)[1]
    total_bad += check("banco 4", rom[0x4000:0x6000], 0x4000)[1]
    print("\nRESULTADO:", "decodificador correcto" if total_bad == 0
          else f"{total_bad} diferencias: pásaselas a Claude")


if __name__ == "__main__":
    main()
