"""
compare_ciclos.py - Compara frame a frame una partida en MAME y en el port.

    python3 tools/compare_ciclos.py out/ciclos_mame.txt out/ciclos_port.txt [desde]

Los dos ficheros salen de mame/ciclos.lua y de `gng_headless --ciclos`: en cada
vblank, los registros del 6809 y una suma de la RAM de variables (0000-07ff).

Los registros sirven poco para comparar: MAME ejecuta el procesador a trozos y
su foto puede caer una instrucción antes o después. La suma de la RAM es más
fiable: solo cambia cuando el juego hace algo. Aun así, si en ese momento hay
un bucle escribiendo en esa zona (los tests del arranque) salen diferencias
sueltas; por eso solo cuenta como separación si la suma difiere 4 frames
seguidos. 'desde' (por defecto 311, cuando el juego activa las interrupciones)
permite saltarse el arranque.
"""
import sys


def load(path):
    rows = {}
    for line in open(path):
        if line.startswith("#") or not line.strip():
            continue
        p = line.split()
        rows[int(p[0])] = p[1:]
    return rows


def first_split(mame, port, off, desde):
    run, start = 0, None
    for f in sorted(mame):
        if f < desde or f + off not in port:
            continue
        if mame[f][9] != port[f + off][9]:
            run += 1
            if run == 1:
                start = f
            if run == 4:
                return start
        else:
            run = 0
    return None


def main():
    if len(sys.argv) not in (3, 4):
        print(__doc__)
        sys.exit(1)
    mame, port = load(sys.argv[1]), load(sys.argv[2])
    desde = int(sys.argv[3]) if len(sys.argv) == 4 else 311
    best = None
    for off in (-2, -1, 0, 1, 2):
        s = first_split(mame, port, off, desde)
        key = s if s is not None else 10**9
        if best is None or key > best[1]:
            best = (off, key)
    off, s = best
    last = max(f for f in mame if f + off in port)
    if s == 10**9:
        print(f"Numeración desplazada {off:+d}; la RAM de variables coincide desde el frame {desde} "
              f"hasta el {last} (último comparado).")
    else:
        print(f"Numeración desplazada {off:+d}; la RAM de variables coincide desde el frame {desde} "
              f"hasta el {s - 1} y se separa en el {s}.")


if __name__ == "__main__":
    main()
