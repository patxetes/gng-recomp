"""
gng_rom.py - Carga y verifica el set de ROMs 'gngb' (Ghosts'n Goblins, Capcom 1985)
(En MAME 0.289 se llama 'gngb'; el 'gng' actual es otra revisión del programa)
y lo organiza en las mismas "regiones" que usa MAME (src/mame/capcom/gng.cpp).

Uso como módulo:
    from gng_rom import load_regions
    regions = load_regions("roms/gngb.zip")
    regions["maincpu"]   # bytes, 0x18000
    regions["sprites"]   # bytes, 0x20000

Uso como script (solo verifica):
    python3 tools/gng_rom.py roms/gngb.zip
"""
import sys
import zipfile
import zlib

# nombre -> (tamaño, crc32). Valores tomados del dump que tienes; coinciden
# con los del set 'gngb' de MAME 0.289. Si algún CRC no cuadra, avisamos (no abortamos).
ROMS = {
    "gg4.bin":  (0x4000, 0x66606beb),   # CPU principal 6809: 4000-7fff
    "gg3.bin":  (0x8000, 0x9e01c65e),   # CPU principal 6809: 8000-ffff
    "gg5.bin":  (0x8000, 0xd6397b2b),   # CPU principal 6809: páginas de banco 0-3
    "gg2.bin":  (0x8000, 0x615f5b6f),   # CPU de sonido Z80: 0000-7fff
    "gg1.bin":  (0x4000, 0xecfccf07),   # caracteres 8x8 (capa de texto)
    "gg11.bin": (0x4000, 0xddd56fa9),   # tiles 16x16, plano 1 (0-1)
    "gg10.bin": (0x4000, 0x7302529d),   # tiles 16x16, plano 1 (2-3)
    "gg9.bin":  (0x4000, 0x20035bda),   # tiles plano 2 (0-1)
    "gg8.bin":  (0x4000, 0xf12ba271),   # tiles plano 2 (2-3)
    "gg7.bin":  (0x4000, 0xe525207d),   # tiles plano 3 (0-1)
    "gg6.bin":  (0x4000, 0x2d77e9b2),   # tiles plano 3 (2-3)
    "gg17.bin": (0x4000, 0x93e50a8f),   # sprites 0, planos 1-2
    "gg16.bin": (0x4000, 0x06d7e5ca),   # sprites 1, planos 1-2
    "gg15.bin": (0x4000, 0xbc1fe02d),   # sprites 2, planos 1-2
    "gg14.bin": (0x4000, 0x6aaf12f9),   # sprites 0, planos 3-4
    "gg13.bin": (0x4000, 0xe80c3fca),   # sprites 1, planos 3-4
    "gg12.bin": (0x4000, 0x7780a925),   # sprites 2, planos 3-4
    "tbp24s10.14k": (0x100, 0x0eaf5158),  # PROM de vídeo (temporización, no colores)
    "63s141.2e":    (0x100, 0x4a1285a4),  # PROM de prioridades
}

# Disposición de cada región: (nombre_rom, offset_en_region)
LAYOUT = {
    "maincpu": (0x18000, 0x00, [("gg4.bin", 0x04000), ("gg3.bin", 0x08000), ("gg5.bin", 0x10000)]),
    "audiocpu": (0x10000, 0x00, [("gg2.bin", 0x0000)]),
    "chars": (0x4000, 0x00, [("gg1.bin", 0x0000)]),
    "tiles": (0x18000, 0x00, [
        ("gg11.bin", 0x00000), ("gg10.bin", 0x04000),
        ("gg9.bin",  0x08000), ("gg8.bin",  0x0c000),
        ("gg7.bin",  0x10000), ("gg6.bin",  0x14000)]),
    # Los huecos 0xc000-0xffff y 0x1c000-0x1ffff van rellenos de 0xFF (= transparente)
    "sprites": (0x20000, 0xFF, [
        ("gg17.bin", 0x00000), ("gg16.bin", 0x04000), ("gg15.bin", 0x08000),
        ("gg14.bin", 0x10000), ("gg13.bin", 0x14000), ("gg12.bin", 0x18000)]),
    "proms": (0x200, 0x00, [("tbp24s10.14k", 0x000), ("63s141.2e", 0x100)]),
}


def read_zip(path):
    files = {}
    with zipfile.ZipFile(path) as z:
        for info in z.infolist():
            if info.is_dir():
                continue
            name = info.filename.rsplit("/", 1)[-1].lower()
            files[name] = z.read(info)
    return files


def verify(files, verbose=True):
    ok = True
    for name, (size, crc) in ROMS.items():
        data = files.get(name)
        if data is None:
            print(f"  FALTA   {name}")
            ok = False
            continue
        got = zlib.crc32(data)
        if len(data) != size:
            print(f"  TAMAÑO  {name}: {len(data)} (esperado {size})")
            ok = False
        elif got != crc:
            print(f"  CRC     {name}: {got:08x} (esperado {crc:08x})  <- otra revisión?")
        elif verbose:
            print(f"  ok      {name}")
    return ok


def load_regions(path, verbose=False):
    files = read_zip(path)
    if not verify(files, verbose=verbose):
        raise SystemExit("El set de ROMs está incompleto o tiene tamaños incorrectos.")
    regions = {}
    for rname, (size, fill, parts) in LAYOUT.items():
        buf = bytearray([fill]) * size
        for fname, off in parts:
            d = files[fname]
            buf[off:off + len(d)] = d
        regions[rname] = bytes(buf)
    return regions


# ---- Varias versiones (tools/versions.py) --------------------------------

def index_roms(romdir="roms"):
    """Todos los ficheros de todos los zip de romdir, indexados por CRC32."""
    import os
    by_crc = {}
    for fn in sorted(os.listdir(romdir)):
        if not fn.lower().endswith(".zip"):
            continue
        try:
            for name, data in read_zip(os.path.join(romdir, fn)).items():
                by_crc.setdefault(zlib.crc32(data), data)
            # Algunas placas usan chips de 32 KB con dos de 16 KB dentro (gnga):
            # indexamos también cada mitad
            for name, data in read_zip(os.path.join(romdir, fn)).items():
                if len(data) == 0x8000:
                    by_crc.setdefault(zlib.crc32(data[:0x4000]), data[:0x4000])
                    by_crc.setdefault(zlib.crc32(data[0x4000:]), data[0x4000:])
        except zipfile.BadZipFile:
            print(f"  aviso: {fn} no es un zip válido")
    return by_crc


def load_version(vid, by_crc):
    """Regiones de la versión vid, o (None, [chips que faltan])."""
    from versions import VERSIONS
    v = VERSIONS[vid]
    files, missing = {}, []
    for name, (size, crc) in ROMS.items():
        pieces = v["chips"].get(name, [(crc, size)])
        if not pieces:                      # chip que esta versión no usa
            fill = next((f for _, f, parts in LAYOUT.values() if any(n == name for n, _ in parts)), 0)
            files[name] = bytes([fill]) * size  # en los sprites, 0xFF = transparente
            continue
        data = b""
        for pcrc, psize in pieces:
            d = by_crc.get(pcrc)
            if d is None or len(d) != psize:
                missing.append(f"{name} (crc {pcrc:08x})")
                break
            data += d
        else:
            files[name] = data
    if missing:
        return None, missing
    regions = {}
    for rname, (size, fill, parts) in LAYOUT.items():
        buf = bytearray([fill]) * size
        for fname, off in parts:
            d = files[fname]
            buf[off:off + len(d)] = d
        regions[rname] = bytes(buf)
    return regions, []


if __name__ == "__main__":
    if len(sys.argv) != 2:
        print(__doc__)
        sys.exit(1)
    print(f"Verificando {sys.argv[1]}")
    regions = load_regions(sys.argv[1], verbose=True)
    print("\nRegiones:")
    for k, v in regions.items():
        print(f"  {k:9s} {len(v):#08x} bytes")
