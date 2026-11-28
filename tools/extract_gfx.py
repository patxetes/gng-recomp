"""
extract_gfx.py - Decodifica los gráficos de Ghosts'n Goblins y los guarda como PNG.

Reproduce los 'gfx_layout' de MAME (gng.cpp): cada píxel se arma leyendo un bit
de cada "plano" en posiciones concretas de la ROM. Así sabemos exactamente
cómo guarda la placa los gráficos, y este mismo código nos servirá después
para el renderizador del port.

    python3 tools/extract_gfx.py roms/gnga.zip out/

Genera:
    out/chars.png    1024 caracteres 8x8   (2 bits/píxel, capa de texto)
    out/tiles.png    1024 tiles 16x16      (3 bits/píxel, escenarios)
    out/sprites.png  1024 sprites 16x16    (4 bits/píxel, personajes)

OJO: la paleta de colores NO está en la ROM de gráficos: la CPU la escribe en
RAM (0x3800-0x39ff) mientras juega. Por eso aquí usamos grises provisionales.
Los colores reales los sacaremos de MAME en el siguiente paso.
"""
import os
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gng_rom import load_regions  # noqa: E402


def decode_gfx(region, width, height, planes, xoffs, yoffs, char_inc, total):
    """Equivalente a la decodificación gfx_layout de MAME.
    Todos los offsets van en BITS. Bit 0 = bit más significativo del byte 0.
    planes[0] es el bit más alto del valor de color del píxel."""
    bits = np.unpackbits(np.frombuffer(region, dtype=np.uint8))  # MSB primero
    n = len(planes)
    out = np.zeros((total, height, width), dtype=np.uint8)
    base = np.arange(total)[:, None, None] * char_inc
    pos = base + np.array(yoffs)[None, :, None] + np.array(xoffs)[None, None, :]
    for i, p in enumerate(planes):
        out |= (bits[pos + p] << (n - 1 - i)).astype(np.uint8)
    return out


def frac(region, num, den):
    """RGN_FRAC(num, den) de MAME, en bits."""
    return len(region) * 8 * num // den


def decode_all(regions):
    ch = regions["chars"]
    chars = decode_gfx(
        ch, 8, 8,
        planes=[4, 0],
        xoffs=[0, 1, 2, 3, 8 + 0, 8 + 1, 8 + 2, 8 + 3],
        yoffs=[i * 16 for i in range(8)],
        char_inc=16 * 8, total=len(ch) // 16)

    t = regions["tiles"]
    tiles = decode_gfx(
        t, 16, 16,
        planes=[frac(t, 2, 3), frac(t, 1, 3), frac(t, 0, 3)],
        xoffs=list(range(8)) + [16 * 8 + i for i in range(8)],
        yoffs=[i * 8 for i in range(16)],
        char_inc=32 * 8, total=len(t) // 3 // 32)

    s = regions["sprites"]
    half = frac(s, 1, 2)
    sprites = decode_gfx(
        s, 16, 16,
        planes=[half + 4, half + 0, 4, 0],
        xoffs=[0, 1, 2, 3, 8, 9, 10, 11,
               32 * 8 + 0, 32 * 8 + 1, 32 * 8 + 2, 32 * 8 + 3,
               33 * 8 + 0, 33 * 8 + 1, 33 * 8 + 2, 33 * 8 + 3],
        yoffs=[i * 16 for i in range(16)],
        char_inc=64 * 8, total=len(s) // 2 // 64)
    return chars, tiles, sprites


def grey_palette(nbits, transparent=None):
    n = 1 << nbits
    pal = [(int(255 * i / (n - 1)),) * 3 for i in range(n)]
    if transparent is not None:
        pal[transparent] = (40, 20, 60)   # morado oscuro = transparente
    return np.array(pal, dtype=np.uint8)


def sheet(gfx, palette, cols=32, scale=2, gap=1):
    total, h, w = gfx.shape
    rows = (total + cols - 1) // cols
    img = np.full((rows * (h + gap) + gap, cols * (w + gap) + gap, 3), 90, np.uint8)
    for i in range(total):
        r, c = divmod(i, cols)
        y, x = gap + r * (h + gap), gap + c * (w + gap)
        img[y:y + h, x:x + w] = palette[gfx[i]]
    im = Image.fromarray(img)
    return im.resize((im.width * scale, im.height * scale), Image.NEAREST)


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        sys.exit(1)
    rom, outdir = sys.argv[1], sys.argv[2]
    os.makedirs(outdir, exist_ok=True)
    chars, tiles, sprites = decode_all(load_regions(rom))

    # Píxel transparente: chars = 3, sprites = 15 (como en MAME)
    sheet(chars, grey_palette(2, transparent=3), cols=64, scale=2).save(f"{outdir}/chars.png")
    sheet(tiles, grey_palette(3), cols=32, scale=2).save(f"{outdir}/tiles.png")
    sheet(sprites, grey_palette(4, transparent=15), cols=32, scale=2).save(f"{outdir}/sprites.png")
    print(f"chars:   {chars.shape[0]} de 8x8")
    print(f"tiles:   {tiles.shape[0]} de 16x16")
    print(f"sprites: {sprites.shape[0]} de 16x16")
    print(f"PNG guardados en {outdir}/")


if __name__ == "__main__":
    main()
