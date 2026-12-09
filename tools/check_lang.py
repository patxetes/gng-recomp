#!/usr/bin/env python3
"""
check_lang.py - Revisa un fichero de idioma (lang/xx.txt) contra el castellano
(src/lang_es.def): claves que faltan o sobran, %d/%s que no coinciden,
textos que no caben en pantalla y caracteres que la fuente de la ROM no tiene.

    python3 tools/check_lang.py lang/en.txt
    python3 tools/check_lang.py            (el castellano y todos los de lang/)
"""
import glob
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FONT = set("ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789 .,:;!?'()/+-<>%")
EXTRA = set("ÁÉÍÓÚÀÈÌÒÙÂÊÎÔÛÄËÏÖÜÃÕÑÇ¡¿")      # se dibujan con su marca
EXTRA |= set("АБВГДЕЁЖЗИЙКЛМНОПРСТУФХЦЧШЩЪЫЬЭЮЯ")  # cirílico (src/cyr_font.h)
VERSION_IDS = ["GNGB", "GNG", "GNGA", "GNGC", "GNGT", "MAKAIMUR", "MAKAIMURB", "MAKAIMURC",
               "MAKAIMURG", "GNGPROT", "GNGBL", "GNGBLA", "GNGBLITA", "MAKAIMURBBL", "DIAMRUN"]


def limit(key):
    """Caracteres que caben, según dónde sale el texto (None = sin límite)"""
    if key.startswith(("C_", "WINDOW_")):
        return None                                  # consola y ventana
    if key.startswith("DBG_"):
        return 19                                    # etiquetas de la página DEPURACIÓN
    if key.startswith(("DIP_", "ITEM_")):
        return 13                                    # etiquetas de los submenús
    if key.startswith(("H_", "LOADING_")) or key.endswith("_DESC"):
        return 32                                    # línea de ayuda (centrada)
    if key.endswith("_NAME") and key.startswith("VERSION_"):
        return 14
    if key.startswith(("MSG_", "P_", "W_", "TAG_")):
        return 60                                    # fuente pequeña
    if key in ("SC_STAGE", "SC_FLAGS"):
        return 4
    if key.startswith("ACT_"):
        return 9                                     # acciones de la página de controles
    if key.startswith(("FOOT_", "MENU_", "SCORES_", "EXPORT_")) or key in ("TITLE_MAIN", "CTRL_DEFAULT"):
        return 28
    return 14                                        # valores


def sig(s):
    return re.findall(r"%[-+ #0-9.]*([a-zA-Z*])", s.replace("%%", ""))


def load_es():
    text = open(os.path.join(ROOT, "src/lang_es.def"), encoding="utf-8").read()
    return {k: v for k, v in re.findall(r'^X\((\w+),\s*"((?:[^"\\]|\\.)*)"\)', text, re.M)}


def load(path):
    out = {}
    for n, line in enumerate(open(path, encoding="utf-8"), 1):
        line = line.strip()
        if not line or line.startswith("#") or "=" not in line:
            continue
        k, v = (x.strip() for x in line.split("=", 1))
        if len(v) >= 2 and v[0] == v[-1] == '"':
            v = v[1:-1]
        out[k] = (v, n)
    return out


def check(path, es):
    problems = 0
    lang = load(path)
    known = set(es) | {f"VERSION_{i}_{s}" for i in VERSION_IDS for s in ("NAME", "DESC")}
    for k in es:
        if k not in lang:
            print(f"{path}: falta {k} (sale en castellano)")
            problems += 1
    for k, (v, n) in lang.items():
        where = f"{path}:{n}: {k}"
        if k not in known:
            print(f"{where}: clave desconocida")
            problems += 1
            continue
        if k in es and sig(es[k]) != sig(v):
            print(f"{where}: los % no coinciden con el castellano ({es[k]!r})")
            problems += 1
        lim = limit(k)
        if lim is None:
            continue
        shown = re.sub(r"%[-+ #0-9.]*[a-zA-Z]", "0", v)
        if len(shown) > lim:
            print(f"{where}: {len(shown)} caracteres, caben {lim}")
            problems += 1
        bad = {c for c in v.upper() if c not in FONT and c not in EXTRA}
        if k.endswith("_DR"):       # solo con Diamond Run: la fuente del port tiene '*'
            bad.discard("*")
        if bad and not k.startswith(("MSG_", "P_", "W_", "TAG_")):
            print(f"{where}: la fuente no tiene {''.join(sorted(bad))!r}")
            problems += 1
    return problems


def main():
    es = load_es()
    files = sys.argv[1:] or sorted(glob.glob(os.path.join(ROOT, "lang", "*.txt")))
    # el castellano también tiene que caber
    total = 0
    for k, v in es.items():
        lim = limit(k)
        shown = re.sub(r"%[-+ #0-9.]*[a-zA-Z]", "0", v)
        if lim and len(shown) > lim:
            print(f"src/lang_es.def: {k}: {len(shown)} caracteres, caben {lim}")
            total += 1
    for f in files:
        total += check(f, es)
    print("sin problemas" if not total else f"{total} problema(s)")
    return 1 if total else 0


if __name__ == "__main__":
    sys.exit(main())
