"""
find_version_data.py - Localiza en una ROM los datos que necesita
tools/versions.py para una versión nueva.

    python3 tools/find_version_data.py gg4.bin gg3.bin gg5.bin

(los tres chips del programa del 6809, en ese orden: 4000-7fff, 8000-ffff y
bancos; si un chip viene partido en dos, júntalos antes con cat)

Busca:
  - el bloque de 0x4E bytes que el juego copia a RAM en 1a00 (en gngb sale
    de 55d1 del banco 3). Se busca por sus primeros bytes.
  - los dos puntos del modo dios: el principio de las rutinas de colisión de
    Arthur con enemigos y con proyectiles (`ldb <$AD ; bne ...`), y el RTS al
    que saltan cuando Arthur es invulnerable. La primera es la de enemigos.
"""
import sys

RAM_CODE_START = bytes.fromhex("108e5ff0860497e48e400096e4b73e00")
# Principio de las dos rutinas de colisión: ldb <$AD ; bne RTS ; [...] ldy #$0510 ; ldb -16,y
# (makaimur, la revisión A, mete entre medias "lda <$41 ; bita #$80 ; bne RTS":
#  el interruptor de invencibilidad, DSW2 bit 7)
COLLISION_BODY = bytes.fromhex("108e0510e630")


def main():
    if len(sys.argv) != 4:
        print(__doc__)
        sys.exit(1)
    rom = bytearray(0x18000)
    for path, off, size in zip(sys.argv[1:], (0x4000, 0x8000, 0x10000), (0x4000, 0x8000, 0x8000)):
        d = open(path, "rb").read()
        if len(d) != size:
            sys.exit(f"{path}: {len(d)} bytes, esperaba {size}")
        rom[off:off + size] = d

    i = rom.find(RAM_CODE_START, 0x10000)
    if i < 0:
        print("código en RAM: NO ENCONTRADO")
    else:
        bank, addr = (i - 0x10000) // 0x2000, 0x4000 + (i - 0x10000) % 0x2000
        print(f"código en RAM: banco {bank}, {addr:#06x}   -> ram_code=0x{addr:04X}"
              + ("" if bank == 3 else "   (¡OJO: no es el banco 3!)"))

    hooks = []
    cands = []
    j = rom.find(b"\xd6\xad\x26", 0x6000, 0x10000)
    while j >= 0:
        if rom[j + 4:j + 10] == COLLISION_BODY or rom[j + 10:j + 16] == COLLISION_BODY:
            cands.append(j)
        j = rom.find(b"\xd6\xad\x26", j + 1, 0x10000)
    if len(cands) != 2:
        print(f"modo dios: {len(cands)} rutinas candidatas (esperaba 2), revisar a mano")
    for name, a in zip(("enemigos", "proyectiles"), cands if len(cands) == 2 else []):
        t = a + 4 + rom[a + 3]          # destino del bne: el RTS
        ok = rom[t] == 0x39
        extra = "  (con interruptor de invencibilidad DSW2 bit 7)" if rom[a + 4:a + 10] != COLLISION_BODY else ""
        print(f"modo dios ({name}): {a:#06x} -> RTS {t:#06x}" + ("" if ok else "  (¡no es RTS, revisar!)") + extra)
        hooks.append((a, t))
    if len(hooks) == 2:
        (a1, t1), (a2, t2) = hooks
        print(f"\nhooks={{0x{a1:04X}: (0x{t1:04X}, HOOK_GOD_ENEMY), 0x{a2:04X}: (0x{t2:04X}, HOOK_GOD_SHOT)}},")


if __name__ == "__main__":
    main()
