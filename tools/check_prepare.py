"""
check_prepare.py - Checks that the C tools (src/prepare/) and the Python ones give the same result.

    make check-prepare
    python3 tools/check_prepare.py build/gng_prepare roms

Compares, byte for byte, the generated C code and the data of every version
found in roms/, and the whole version table (also of the versions whose ROMs
are not there). Exits with 1 if anything differs.
"""
import filecmp
import os
import subprocess
import sys
import tempfile
import time

TOOLS = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, TOOLS)
sys.dont_write_bytecode = True
from versions import VERSIONS  # noqa: E402


def python_table():
    """The table of versions.py, written as 'gng_prepare --table' does."""
    rows = []
    for vid, v in VERSIONS.items():
        ram = -1 if v["ram_code"] == "ninguno" else v["ram_code"]
        hw = {"HW_GNG": 0, "HW_DIAMRUN": 1}[v.get("hw", "HW_GNG")]
        row = [vid, v["name"], v["desc"], v["code"], ram, v["cross"], v.get("invincible", 0), hw, v.get("hidden", 0)]
        row += [f"hook {a:04x} {dest:04x} {hid}" for a, (dest, hid) in v["hooks"].items()]
        row += [" ".join([f"chip {name}"] + [f"{crc:08x}:{size:x}" for crc, size in parts])
                for name, parts in v["chips"].items()]
        rows.append("|".join(str(x) for x in row))
    return rows


def tree(root):
    """Data and generated code; the stamps and the files for make are Python only."""
    return {os.path.relpath(os.path.join(d, f), root).replace(os.sep, "/")
            for d, _, files in os.walk(root) for f in files if f.endswith((".bin", ".c")) and f != "versions.c"}


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        sys.exit(2)
    exe, roms = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
    bad = 0

    c_rows = subprocess.run([exe, "--table"], check=True, capture_output=True).stdout.decode("utf-8").splitlines()
    py_rows = python_table()
    if c_rows != py_rows:
        for c, p in zip(c_rows + [""] * len(py_rows), py_rows + [""] * (len(c_rows) - len(py_rows))):
            if c != p:
                print(f"  table differs:\n    C      {c}\n    Python {p}")
        bad += 1
    else:
        print(f"Version table: {len(py_rows)} versions, identical")

    with tempfile.TemporaryDirectory() as tmp:
        t0 = time.time()
        subprocess.run([sys.executable, "-B", os.path.join(TOOLS, "build_versions.py"), roms],
                       cwd=tmp, check=True, stdout=subprocess.DEVNULL)
        t1 = time.time()
        subprocess.run([exe, os.path.join(tmp, "c"), roms], check=True, stdout=subprocess.DEVNULL)
        t2 = time.time()
        py, c = os.path.join(tmp, "build"), os.path.join(tmp, "c")
        names_py, names_c = tree(py), tree(c)
        for f in sorted(names_py ^ names_c):
            print(f"  only in {'Python' if f in names_py else 'C'}: {f}")
            bad += 1
        same = 0
        for f in sorted(names_py & names_c):
            if filecmp.cmp(os.path.join(py, f), os.path.join(c, f), shallow=False):
                same += 1
            else:
                print(f"  different: {f}")
                bad += 1
        print(f"Generated files: {same} identical, {bad} problems (Python {t1 - t0:.1f} s, C {t2 - t1:.1f} s)")
    sys.exit(1 if bad else 0)


if __name__ == "__main__":
    main()
