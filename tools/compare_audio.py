"""
compare_audio.py - Compara dos grabaciones de la misma partida (MAME y la nuestra).

    python3 tools/compare_audio.py out/mame_partida.wav out/partida.wav out/comparacion.png

Las alinea en el tiempo (correlación de sus envolventes), compara el volumen
segundo a segundo y dibuja los dos espectrogramas uno encima del otro.
"""
import sys
import wave

import numpy as np
from PIL import Image, ImageDraw


def load(path):
    w = wave.open(path)
    n, ch, sw, sr = w.getnframes(), w.getnchannels(), w.getsampwidth(), w.getframerate()
    raw = w.readframes(n)
    x = np.frombuffer(raw, {2: np.int16, 4: np.int32}[sw]).astype(float)
    x /= 32768.0 if sw == 2 else 2 ** 31
    if ch > 1:
        x = x.reshape(-1, ch).mean(axis=1)
    return x, sr


def resample(x, sr, to):
    if sr == to:
        return x
    t = np.arange(0, len(x) / sr, 1 / to)
    return np.interp(t, np.arange(len(x)) / sr, x)


def envelope(x, sr, hop=0.01):
    h = int(sr * hop)
    n = len(x) // h
    return np.sqrt((x[:n * h].reshape(n, h) ** 2).mean(axis=1) + 1e-12)


def spectrogram(x, sr, width, height=200):
    n = 2048
    hop = max(1, (len(x) - n) // width)
    cols = []
    for i in range(width):
        seg = x[i * hop:i * hop + n]
        if len(seg) < n:
            seg = np.pad(seg, (0, n - len(seg)))
        sp = np.abs(np.fft.rfft(seg * np.hanning(n)))[: n // 2]
        cols.append(20 * np.log10(sp + 1e-6))
    s = np.array(cols).T                         # frecuencia x tiempo
    # eje de frecuencia logarítmico de 50 Hz a 12 kHz
    f = np.fft.rfftfreq(n, 1 / sr)[: n // 2]
    rows = np.geomspace(50, 12000, height)[::-1]
    img = np.array([s[np.searchsorted(f, r)] for r in rows])
    img = np.clip((img + 20) / 80, 0, 1)
    return (img * 255).astype(np.uint8)


def main():
    if len(sys.argv) != 4:
        print(__doc__)
        sys.exit(1)
    a, sra = load(sys.argv[1])
    b, srb = load(sys.argv[2])
    sr = 48000
    a, b = resample(a, sra, sr), resample(b, srb, sr)

    ea, eb = envelope(a, sr), envelope(b, sr)
    ea_n, eb_n = np.log(ea), np.log(eb)
    best, best_lag = -1e9, 0
    for lag in range(-300, 301):                  # ±3 s en pasos de 10 ms
        if lag >= 0:
            x, y = ea_n[lag:], eb_n[: len(eb_n) - lag]
        else:
            x, y = ea_n[: len(ea_n) + lag], eb_n[-lag:]
        m = min(len(x), len(y))
        c = np.corrcoef(x[:m], y[:m])[0, 1]
        if c > best:
            best, best_lag = c, lag
    shift = best_lag * int(sr * 0.01)
    if shift >= 0:
        a = a[shift:]
    else:
        b = b[-shift:]
    m = min(len(a), len(b))
    a, b = a[:m], b[:m]
    print(f"Desfase: {best_lag * 10} ms (correlación de envolventes {best:.3f})")
    ra, rb = np.sqrt((a ** 2).mean()), np.sqrt((b ** 2).mean())
    print(f"Volumen medio: MAME {ra:.4f}, nuestro {rb:.4f}  (nuestro/MAME = {rb / ra:.2f})")
    print("Segundo a segundo (RMS MAME / nuestro / relación):")
    for s in range(0, m // sr):
        x, y = a[s * sr:(s + 1) * sr], b[s * sr:(s + 1) * sr]
        rx, ry = np.sqrt((x ** 2).mean()), np.sqrt((y ** 2).mean())
        print(f"  {s:3d}s  {rx:.4f}  {ry:.4f}  {ry / rx if rx > 1e-4 else float('nan'):.2f}")

    w = 1200
    sa, sb = spectrogram(a, sr, w), spectrogram(b, sr, w)
    img = Image.new("L", (w, sa.shape[0] * 2 + 30), 0)
    img.paste(Image.fromarray(sa), (0, 15))
    img.paste(Image.fromarray(sb), (0, sa.shape[0] + 30))
    d = ImageDraw.Draw(img)
    d.text((4, 1), "MAME", fill=255)
    d.text((4, sa.shape[0] + 16), "recompilado", fill=255)
    img.save(sys.argv[3])
    print(f"Espectrogramas en {sys.argv[3]}")


if __name__ == "__main__":
    main()
