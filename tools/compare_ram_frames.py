"""
compare_ram_frames.py - Compara la RAM (0000-1fff) frame a frame entre MAME y el port.

    python3 tools/compare_ram_frames.py out/ram_mame.bin out/ram_port.bin

Ficheros de mame/ram_frames.lua y `gng_headless --ramframes`: registros de
4 bytes (número de frame) + 8 KB de RAM. Prueba los desfases de numeración
-2..+2 y, con el que más frames iguales da seguidos, dice en qué frame
aparece la primera diferencia y qué direcciones cambian.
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


def main():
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
