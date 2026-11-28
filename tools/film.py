"""
film.py - Convierte una serie de capturas (gng_headless --film) en un GIF animado.

    ./build/gng_headless --film 3600 4 out/film
    python3 tools/film.py roms/gngb.zip out/film out/demo.gif

Con una captura cada 4 frames, el GIF va a 15 imágenes por segundo,
a la velocidad real del juego.
"""
import glob
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gng_rom import load_regions  # noqa: E402
from render_frame import load_frame, render  # noqa: E402
import render_frame as rf  # noqa: E402
from extract_gfx import decode_all  # noqa: E402

FRAME_MS = 1000 / 59.637


def main():
    if len(sys.argv) != 4:
        print(__doc__)
        sys.exit(1)
    rom, folder, out = sys.argv[1:]
    files = sorted(glob.glob(f"{folder}/f*.bin"))
    if not files:
        sys.exit(f"No hay capturas en {folder}/")
    regions = load_regions(rom)
    gfx = decode_all(regions)
    rf.decode_all = lambda r: gfx                   # decodificar los gráficos una sola vez
    frames = []
    for i, path in enumerate(files):
        pal, sx, sy, ram = load_frame(path)
        img = render(regions, pal, sx, sy, ram)
        frames.append(img.resize((img.width * 2, img.height * 2)).convert("P", dither=None))
        if i % 50 == 0:
            print(f"  {i}/{len(files)}")
    step = int(os.path.basename(files[1])[1:6]) - int(os.path.basename(files[0])[1:6]) \
        if len(files) > 1 else 1
    frames[0].save(out, save_all=True, append_images=frames[1:], loop=0,
                   duration=round(step * FRAME_MS), optimize=False)
    print(f"{out}: {len(frames)} imágenes")


if __name__ == "__main__":
    main()
