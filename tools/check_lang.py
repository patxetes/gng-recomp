#!/usr/bin/env python3
"""
check_lang.py - Checks a language file (lang/xx.txt) against English
(src/lang_en.def): missing or extra keys, %d/%s that do not match, texts that
do not fit on screen and characters that the ROM font does not have.

    python3 tools/check_lang.py lang/en.txt
    python3 tools/check_lang.py            (English and all those in lang/)
    python3 tools/check_lang.py --template > lang/fr.txt   (start a new language)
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
    if key.startswith(("H_", "LOADING_", "ABOUT_", "ACH_")) or key.endswith("_DESC"):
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


def load_en():
    text = open(os.path.join(ROOT, "src/lang_en.def"), encoding="utf-8").read()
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


def check(path, en):
    problems = 0
    lang = load(path)
    known = set(en) | {f"VERSION_{i}_{s}" for i in VERSION_IDS for s in ("NAME", "DESC")}
    for k in en:
        if k not in lang:
            print(f"{path}: {k} is missing (shown in English)")
            problems += 1
    for k, (v, n) in lang.items():
        where = f"{path}:{n}: {k}"
        if k not in known:
            print(f"{where}: unknown key")
            problems += 1
            continue
        if k in en and sig(en[k]) != sig(v):
            print(f"{where}: the % do not match the English text ({en[k]!r})")
            problems += 1
        lim = limit(k)
        if lim is None:
            continue
        shown = re.sub(r"%[-+ #0-9.]*[a-zA-Z]", "0", v)
        if len(shown) > lim:
            print(f"{where}: {len(shown)} characters, room for {lim}")
            problems += 1
        bad = {c for c in v.upper() if c not in FONT and c not in EXTRA}
        if k.endswith("_DR"):       # solo con Diamond Run: la fuente del port tiene '*'
            bad.discard("*")
        if bad and not k.startswith(("MSG_", "P_", "W_", "TAG_")):
            print(f"{where}: the font does not have {''.join(sorted(bad))!r}")
            problems += 1
    return problems


def template(en):
    """Every text in English, ready to translate the right-hand side."""
    from versions import VERSIONS
    print("# Copy of the English texts: translate the right-hand side of each line.")
    print("# Then: python3 tools/check_lang.py lang/xx.txt\n")
    for k, v in en.items():
        print(f'{k} = "{v}"' if v != v.strip() else f"{k} = {v}")
    for vid, v in VERSIONS.items():
        if not v.get("hw"):             # its name is not translated
            print(f"VERSION_{vid.upper()}_NAME = {v['name']}\nVERSION_{vid.upper()}_DESC = {v['desc']}")
    return 0


def main():
    en = load_en()
    if sys.argv[1:] == ["--template"]:
        return template(en)
    files = sys.argv[1:] or sorted(glob.glob(os.path.join(ROOT, "lang", "*.txt")))
    # English has to fit too
    total = 0
    for k, v in en.items():
        lim = limit(k)
        shown = re.sub(r"%[-+ #0-9.]*[a-zA-Z]", "0", v)
        if lim and len(shown) > lim:
            print(f"src/lang_en.def: {k}: {len(shown)} characters, room for {lim}")
            total += 1
    for f in files:
        total += check(f, en)
    print("no problems" if not total else f"{total} problem(s)")
    return 1 if total else 0


if __name__ == "__main__":
    sys.exit(main())
