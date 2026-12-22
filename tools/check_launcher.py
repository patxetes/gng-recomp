#!/usr/bin/env python3
"""Checks packaging/recomplauncher.json against the port, so that they do not drift apart.

    python3 tools/check_launcher.py [recomplauncher.schema.json]

Every settings key has to be one that src/config.c reads and writes, the defaults have
to be those of the port, and nothing may point outside {install} and {data}. With the
launcher's schema (docs/ in its repository) and the jsonschema package it checks that too.
"""
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
bad = []


def read(path):
    with open(os.path.join(ROOT, path), encoding="utf-8") as f:
        return f.read()


def strings(x):
    if isinstance(x, dict):
        for v in x.values():
            yield from strings(v)
    elif isinstance(x, list):
        for v in x:
            yield from strings(v)
    elif isinstance(x, str):
        yield x


def port_defaults(src):
    """Key in gng.cfg -> default value, from config_defaults() and config_save()"""
    body = src[src.index("void config_defaults"):]
    body = body[:body.index("\n}")]
    fields = dict(re.findall(r"c->(\w+) = (\w+);", body))
    keys = {}
    for key, field in re.findall(r'"(\w+) = %d[^"]*", cfg\.(\w+)', src):
        keys[key] = fields.get(field, "0")      # the others start at 0
    for key in re.findall(r'"(\w+) = %s\\n", cfg\.', src):
        keys.setdefault(key, None)
    return keys


def main():
    m = json.loads(read("packaging/recomplauncher.json"))
    src = read("src/config.c")
    keys = port_defaults(src)
    ids = {i["id"] for i in m["inputs"]}

    for s in m["settings"]:
        used = {k for c in s.get("choices", []) for k in c["set"]}
        if "slider" in s:
            used.add(s["slider"]["key"])
        for k in sorted(used):
            if k not in keys or f'"{k}"' not in src:
                bad.append(f'{s["id"]}: config.c has no key "{k}"')
            elif k not in s.get("defaults", {}):
                bad.append(f'{s["id"]}: no default for "{k}"')
            elif keys[k] is not None and s["defaults"][k] != keys[k]:
                bad.append(f'{s["id"]}: "{k}" is {keys[k]} in the port, {s["defaults"][k]} here')
        if "choices" in s:
            d = s["defaults"]
            if not any(all(d.get(k) == v for k, v in c["set"].items()) for c in s["choices"]):
                bad.append(f'{s["id"]}: no choice is the default one')
    langs = {f[:-4] for f in os.listdir(os.path.join(ROOT, "lang")) if f.endswith(".txt")} | {"en"}
    here = {c["set"]["idioma"] for s in m["settings"] if s["id"] == "language" for c in s["choices"]}
    if langs != here:
        bad.append(f"languages: {sorted(langs)} in the port, {sorted(here)} here")

    for t in strings(m):
        for i in re.findall(r"\{input:([^}]*)\}", t):
            if i not in ids:
                bad.append(f'unknown input "{i}"')
        if re.search(r"\{(home|local|config|documents|appdata)\}", t) or ".." in t.replace("...", "").split("/"):
            bad.append(f"points outside the game's folder: {t}")
    for a in m["actions"]:
        if a["open"] not in m["folders"]:
            bad.append(f'{a["id"]}: unknown folder "{a["open"]}"')
    code = re.search(r"#define EXIT_NO_GAME (\d+)", read("src/main_sdl.c")).group(1)
    if code not in m["exit_codes"]:
        bad.append(f"exit code {code} is not explained")

    if len(sys.argv) > 1:
        import jsonschema
        with open(sys.argv[1], encoding="utf-8") as f:
            schema = json.load(f)
        for e in jsonschema.validators.validator_for(schema)(schema).iter_errors(m):
            bad.append(f"schema: {e.message[:200]}")

    for b in bad:
        print("  " + b)
    print(f'{len(m["settings"])} settings, {len(bad)} problems')
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
