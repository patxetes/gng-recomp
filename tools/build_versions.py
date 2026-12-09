"""
build_versions.py - Prepara todas las versiones del juego que haya en roms/.

    python3 tools/build_versions.py roms [out/trace_unique.log]

Lo llama make. Para cada versión de tools/versions.py cuyos chips estén en
algún zip de roms/ (se buscan por CRC):
  - build/data/<versión>/maincpu.bin, audiocpu.bin, gfx.bin  (datos que carga el juego)
  - build/code_<código>/...  código recompilado (una vez por programa distinto)
  - build/versions.c   tabla de versiones para src/version.c
  - build/versions.mk  lista de objetos para el Makefile
"""
import hashlib
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gng_rom import index_roms, load_version  # noqa: E402
from versions import VERSIONS  # noqa: E402
import recomp  # noqa: E402
from recomp import NCHUNKS, write_if_changed  # noqa: E402



def write_bin_if_changed(path, data):
    try:
        if open(path, "rb").read() == data:
            return
    except FileNotFoundError:
        pass
    with open(path, "wb") as f:
        f.write(data)


def main():
    romdir = sys.argv[1] if len(sys.argv) > 1 else "roms"
    trace = sys.argv[2] if len(sys.argv) > 2 else None
    by_crc = index_roms(romdir)

    found = []
    for vid, v in VERSIONS.items():
        regions, missing = load_version(vid, by_crc)
        if regions is None:
            print(f"  {vid:10s} no está (faltan {len(missing)} chips: {', '.join(missing[:3])}"
                  + (" ..." if len(missing) > 3 else "") + ")")
            continue
        print(f"  {vid:10s} encontrada")
        found.append((vid, v, regions))
    if not found:
        raise SystemExit(f"No hay ninguna versión completa en {romdir}/ (hace falta al menos gngb.zip)")

    os.makedirs("build", exist_ok=True)
    from extract_gfx import decode_all
    code_sets = {}                      # código -> (rom, versión que lo aporta)
    for vid, v, regions in found:
        d = f"build/data/{vid}"        # no en build/<versión>: "gng" chocaría con el ejecutable build/gng
        os.makedirs(d, exist_ok=True)
        write_bin_if_changed(f"{d}/maincpu.bin", regions["maincpu"])
        write_bin_if_changed(f"{d}/audiocpu.bin", regions["audiocpu"][:0x8000])
        write_bin_if_changed(f"{d}/gfx.bin", b"".join(g.tobytes() for g in decode_all(regions)))
        code_sets.setdefault(v["code"], (regions["maincpu"], vid, v))

    # Código recompilado: solo si la ROM o el recompilador han cambiado
    tools = os.path.dirname(os.path.abspath(__file__))
    tool_hash = hashlib.sha1(b"".join(open(os.path.join(tools, f), "rb").read()
                                      for f in ("recomp.py", "dis_main.py", "m6809.py"))).hexdigest()
    for code, (rom, vid, v) in code_sets.items():
        outdir = f"build/code_{code}"
        stamp = f"{outdir}/.sello"
        # Solo depende de la ROM, del recompilador y de los datos de ESTA versión:
        # añadir otra versión a versions.py no obliga a recompilar las demás
        key = hashlib.sha1(rom).hexdigest() + tool_hash + repr((v["ram_code"], sorted(v["hooks"].items()))) + (open(trace, "rb").read().hex()[:64]
                                                            if trace and code == "gngb" else "")
        try:
            if open(stamp).read() == key:
                print(f"  código {code}: sin cambios")
                continue
        except FileNotFoundError:
            pass
        print(f"  código {code}: recompilando")
        recomp.generate(rom, outdir, code, trace if code == "gngb" else None,
                        v["ram_code"], v["hooks"])
        write_if_changed(stamp, key)

    # Tabla de versiones para el runtime
    lines = ['/* GENERADO por tools/build_versions.py. No editar. */',
             '#include "version.h"', '']
    for code in code_sets:
        lines.append(f"void {code}_cpu_run(int32_t budget);")
    lines.append("")
    lines.append("const gng_version_t gng_versions[] = {")
    for vid, v, _ in found:
        lines.append(f'    {{ "{vid}", "{v["name"]}", "{v["desc"]}", {v["code"]}_cpu_run, '
                     f'{v["cross"]}, {v.get("invincible", 0)}, {v.get("hw", "HW_GNG")}, {v.get("hidden", 0)} }},')
    lines.append("};")
    lines.append(f"const int gng_nversions = {len(found)};")
    write_if_changed("build/versions.c", "\n".join(lines) + "\n")

    objs = []
    for code in code_sets:
        objs += [f"build/code_{code}/{code}_code_{n:02d}.o" for n in range(NCHUNKS)]
        objs.append(f"build/code_{code}/{code}_dispatch.o")
    objs.append("build/versions.o")
    write_if_changed("build/versions.mk",
                     "# GENERADO por tools/build_versions.py\nGEN_O := " + " \\\n  ".join(objs) + "\n")
    print(f"Versiones: {', '.join(vid for vid, _, _ in found)}")


if __name__ == "__main__":
    main()
