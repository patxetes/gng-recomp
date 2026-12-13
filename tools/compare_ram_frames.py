"""
compare_ram_frames.py - Compara la RAM (0000-1fff) frame a frame entre MAME y el port.

    python3 tools/compare_ram_frames.py out/ram_mame.bin out/ram_port.bin
    python3 tools/compare_ram_frames.py --resumen out/ram_mame_largo.bin out/ram_port_largo.bin

Ficheros de mame/ram_frames.lua y `gng_headless --ramframes`: registros de
4 bytes (número de frame) + 8 KB de RAM. Prueba los desfases de numeración
-2..+2 y, con el que más frames iguales da seguidos, dice en qué frame
aparece la primera diferencia y qué direcciones cambian.

Con --resumen (para la prueba larga, mame/prueba_larga.lua): no lista los
frames iguales; dice cuántos lo son, el primero distinto con sus direcciones
y en cuántos hay diferencias, leyendo los ficheros poco a poco.
"""
import struct
import sys


def load(path):
    d = open(path, "rb").read()
    rows = {}
    for i in range(0, len(d), 4 + 0x2000):
        f = struct.unpack("<I", d[i:i + 4])[0]
        rows[f] = d[i + 4:i + 4 + 0x2000]
    return rows


REC = 4 + 0x2000


def records(path):
    with open(path, "rb") as f:
        while True:
            r = f.read(REC)
            if len(r) < REC:
                return
            yield struct.unpack("<I", r[:4])[0], r[4:]


def resumen(mame_path, port_path):
    # desfase de numeración con los primeros 300 frames
    head_m = dict(r for _, r in zip(range(300), records(mame_path)))
    lo, hi = min(head_m) - 2, max(head_m) + 2
    head_p = {}
    for f, r in records(port_path):
        if f > hi:
            break
        if f >= lo:
            head_p[f] = r
    best = (0, -1)
    for off in (-2, -1, 0, 1, 2):
        same = sum(1 for f in head_m if f + off in head_p and head_m[f] == head_p[f + off])
        if same > best[1]:
            best = (off, same)
    off = best[0]
    print(f"Numeración desplazada {off:+d}")
    port = records(port_path)
    pf, pr = next(port, (None, None))
    total = equal = differ = 0
    first = None
    for f, m in records(mame_path):
        while pf is not None and pf < f + off:
            pf, pr = next(port, (None, None))
        if pf != f + off:
            continue
        total += 1
        if m == pr:
            equal += 1
            continue
        differ += 1
        if first is None:
            diff = [a for a in range(0x2000) if m[a] != pr[a]]
            first = f
            print(f"Primera diferencia en el frame {f} ({int(f / 59.637) // 60}:{int(f / 59.637) % 60:02d} de partida), "
                  f"{len(diff)} bytes: " + ", ".join(f"${a:04x} mame={m[a]:02x} port={pr[a]:02x}" for a in diff[:16]))
    mins = total / 59.637 / 60
    print(f"{total} frames comparados ({mins:.1f} min): {equal} iguales, {differ} distintos")
    if total and not differ:
        print("RAM idéntica en toda la partida")
    return 0 if total and not differ else 1


def main():
    if len(sys.argv) == 4 and sys.argv[1] == "--resumen":
        sys.exit(resumen(sys.argv[2], sys.argv[3]))
    if len(sys.argv) != 3:
        print(__doc__)
        sys.exit(1)
    mame, port = load(sys.argv[1]), load(sys.argv[2])
    best = None
    for off in (-2, -1, 0, 1, 2):
        same = 0
        for f in sorted(mame):
            if f + off in port and mame[f] == port[f + off]:
                same += 1
            else:
                break
        if best is None or same > best[1]:
            best = (off, same)
    off = best[0]
    print(f"Numeración desplazada {off:+d}")
    shown = 0
    for f in sorted(mame):
        if f + off not in port:
            continue
        m, p = mame[f], port[f + off]
        diff = [a for a in range(0x2000) if m[a] != p[a]]
        if not diff:
            print(f"  frame {f}: igual")
            continue
        print(f"  frame {f}: {len(diff)} bytes distintos: " +
              ", ".join(f"${a:04x} mame={m[a]:02x} port={p[a]:02x}" for a in diff[:16]))
        shown += 1
        if shown >= 6:
            break


if __name__ == "__main__":
    main()
