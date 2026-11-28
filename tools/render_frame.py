"""
render_frame.py - Redibuja una pantalla de Ghosts'n Goblins a partir de una
captura de MAME (out/frame_NNN.bin, generada por mame/dump_frame.lua).

Es nuestra primera implementación del "chip de vídeo" de la placa, escrita a
partir del driver de MAME (gng.cpp, parte de vídeo). Si el PNG que genera es
idéntico a la captura de MAME, hemos entendido bien el hardware gráfico.

    python3 tools/render_frame.py roms/gngb.zip out/frame_000.bin [salida.png]

Orden de dibujo (de atrás a delante):
    1. Fondo (tiles 16x16 con scroll)
    2. Sprites
    3. Parte "delantera" de algunos tiles del fondo (tapan a los sprites)
    4. Capa de texto (marcadores, letras)
"""
import os
import sys

import numpy as np
from PIL import Image

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gng_rom import load_regions  # noqa: E402
from extract_gfx import decode_all  # noqa: E402

RAM_SPRITES = 0x1E00   # 0x200 bytes, 128 sprites de 4 bytes
RAM_FG = 0x2000        # capa de texto: 0x400 códigos + 0x400 atributos
RAM_BG = 0x2800        # fondo:         0x400 códigos + 0x400 atributos

# Bases de color en la paleta de 256 (gfxdecode de gng.cpp)
BASE_BG, BASE_SPR, BASE_FG = 0x00, 0x40, 0x80
VISIBLE_Y = (16, 240)  # la pantalla visible son las líneas 16..239


def decode_palette(raw):
    """Paleta de la placa: 256 colores de 12 bits (formato RGBx_444 de MAME).
    En la captura van primero los bytes de 0x3900 (BBBBxxxx) y luego los de
    0x3800 (RRRRGGGG). Confirmado con el código recompilado del juego."""
    base = np.frombuffer(raw[:256], np.uint8)
    ext = np.frombuffer(raw[256:512], np.uint8)
    r, g, b = ext >> 4, ext & 0x0F, base >> 4
    return (np.stack([r, g, b], axis=1) * 17).astype(np.uint8)


def load_frame(path):
    d = open(path, "rb").read()
    if d[:4] != b"GNGF" or d[4] not in (1, 2):
        raise SystemExit(f"{path} no es una captura válida")
    if d[4] == 1:   # versión antigua: RGB ya convertido (con el verde perdido)
        print("aviso: captura de la versión 1, los colores no serán correctos")
        pal = np.frombuffer(d[5:5 + 768], np.uint8).reshape(256, 3)
        p = 5 + 768
    else:
        pal = decode_palette(d[5:5 + 512])
        p = 5 + 512
    s = d[p:p + 4]
    scroll_x, scroll_y = s[0] | (s[1] << 8), s[2] | (s[3] << 8)
    ram = d[p + 4:p + 4 + 0x3000]
    return pal, scroll_x, scroll_y, ram


def flip(tile, fx, fy):
    if fx:
        tile = tile[:, ::-1]
    if fy:
        tile = tile[::-1, :]
    return tile


def render_bg(tiles, ram):
    """Mapa de fondo de 32x32 tiles de 16x16 (512x512 px), ordenado por columnas.
    Devuelve el índice de paleta de cada píxel y una máscara 'delante de sprites'."""
    pens = np.zeros((512, 512), np.uint16)
    front = np.zeros((512, 512), bool)
    for i in range(0x400):
        attr = ram[RAM_BG + 0x400 + i]
        code = ram[RAM_BG + i] | ((attr & 0xC0) << 2)
        color = attr & 0x07
        t = flip(tiles[code], attr & 0x10, attr & 0x20)
        col, row = divmod(i, 32)             # TILEMAP_SCAN_COLS
        y, x = row * 16, col * 16
        pens[y:y + 16, x:x + 16] = BASE_BG + color * 8 + t
        if attr & 0x08:                      # grupo 1: los colores 0 y 6 quedan detrás,
            front[y:y + 16, x:x + 16] = (t != 0) & (t != 6)  # el resto tapa sprites
    return pens, front


def render(regions, pal, scroll_x, scroll_y, ram):
    chars, tiles, sprites = decode_all(regions)

    # 1. Fondo con scroll (el mapa de 512x512 se repite)
    bg_pens, bg_front = render_bg(tiles, ram)
    ys = (np.arange(256)[:, None] + scroll_y) % 512
    xs = (np.arange(256)[None, :] + scroll_x) % 512
    screen = bg_pens[ys, xs].copy()
    front = bg_front[ys, xs]

    # 2. Sprites: se recorren del último al primero, así el sprite 0 queda encima
    for offs in range(0x200 - 4, -1, -4):
        b0, attr, sy, sx = ram[RAM_SPRITES + offs:RAM_SPRITES + offs + 4]
        sx -= 0x100 * (attr & 0x01)
        code = b0 | ((attr << 2) & 0x300)
        color = (attr >> 4) & 3
        spr = flip(sprites[code], attr & 0x04, attr & 0x08)
        for py in range(16):
            y = sy + py
            if not 0 <= y < 256:
                continue
            for px in range(16):
                x = sx + px
                p = spr[py, px]
                if 0 <= x < 256 and p != 15 and not front[y, x]:
                    screen[y, x] = BASE_SPR + color * 16 + p

    # 3/4. Capa de texto: 32x32 caracteres de 8x8, ordenada por filas
    for i in range(0x400):
        attr = ram[RAM_FG + 0x400 + i]
        code = ram[RAM_FG + i] | ((attr & 0xC0) << 2)
        color = attr & 0x0F
        t = flip(chars[code], attr & 0x10, attr & 0x20)
        row, col = divmod(i, 32)
        y, x = row * 8, col * 8
        region = screen[y:y + 8, x:x + 8]
        mask = t != 3
        region[mask] = BASE_FG + color * 4 + t[mask]

    rgb = pal[screen][VISIBLE_Y[0]:VISIBLE_Y[1]]
    return Image.fromarray(rgb)


def main():
    if len(sys.argv) not in (3, 4):
        print(__doc__)
        sys.exit(1)
    rom, frame = sys.argv[1], sys.argv[2]
    out = sys.argv[3] if len(sys.argv) == 4 else os.path.splitext(frame)[0] + "_render.png"
    pal, sx, sy, ram = load_frame(frame)
    img = render(load_regions(rom), pal, sx, sy, ram)
    img.save(out)
    img.resize((img.width * 3, img.height * 3), Image.NEAREST).save(
        os.path.splitext(out)[0] + "_x3.png")
    print(f"scroll x={sx} y={sy} -> {out} ({img.width}x{img.height}) y versión x3")


if __name__ == "__main__":
    main()
