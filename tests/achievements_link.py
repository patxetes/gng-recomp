#!/usr/bin/env python3
"""Plays the part of RecompLauncher and checks what the port tells it about achievements.

    python3 tests/achievements_link.py build/test_achievements [version]

It needs the test program built with RECOMP_ACH=1. First it checks that the list
(tests/achievements_list.json, the one for the website) matches src/achievements.c.
"""
import json
import os
import re
import socket
import subprocess
import sys
import tempfile
import threading

HERE = os.path.dirname(os.path.abspath(__file__))
exe = os.path.abspath(sys.argv[1])
version = sys.argv[2] if len(sys.argv) > 2 else "gngb"
bad = []


def check(ok, text):
    if not ok:
        bad.append(text)
        print("  FAIL", text)


def plain(s):
    return re.sub(r"[^A-Z0-9]", "", s.upper())


with open(os.path.join(HERE, "achievements_list.json"), encoding="utf-8") as f:
    lst = json.load(f)
with open(os.path.join(HERE, "..", "src", "achievements.c"), encoding="utf-8") as f:
    src = f.read()
with open(os.path.join(HERE, "..", "src", "lang_en.def"), encoding="utf-8") as f:
    texts = dict(re.findall(r'^X\((\w+),\s*"([^"]*)"\)', f.read(), re.M))
code = {m[1]: (m[2], m[3] == "1", texts[m[4]] + " " + texts.get(m[5], "")) for m in re.finditer(
    r'\[A_\w+\] = \{ "(\w+)", "([^"]+)", (\d), \{ TXT_(\w+), TXT_(\w+) \} \}', src)}
events = {a["event"]: a for a in lst["achievements"]}
check(set(code) == set(events), "the list and the code do not have the same ones: %s" % (set(code) ^ set(events)))
for e, (title, extra, text) in code.items():
    a = events.get(e, {})
    check(plain(a.get("title", "")) == plain(title), "title of " + e)
    check(a.get("bonus", False) == extra, "bonus of " + e)
    check(a.get("points") in (5, 10, 25, 50), "points of " + e)
    if e != "superman":             # in the game it says "the same", after the one before
        check(plain(a.get("description", "")) == plain(text), "description of " + e)


def run(folder, *args, version=version):
    """Runs the program with a channel, as the launcher does; what it has said"""
    name = os.path.join(tempfile.mkdtemp(), "rl.sock")
    srv = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    srv.bind(name)
    srv.listen(1)
    got = []

    def serve():
        c, _ = srv.accept()
        with c, c.makefile("rwb") as f:
            for raw in f:
                got.append(json.loads(raw))
                if got[-1]["t"] == "hello":
                    f.write(b'{"t":"quiet"}\n')
                    f.flush()

    t = threading.Thread(target=serve, daemon=True)
    t.start()
    r = subprocess.run([exe, folder, version, *args], env=dict(os.environ, RL_SESSION=name),
                       stdout=subprocess.PIPE, text=True, timeout=170)
    t.join(3)
    check(r.returncode == 0, "the program ended with %d" % r.returncode)
    return got


with tempfile.TemporaryDirectory() as folder:
    got = run(folder)
    kinds = [m["t"] for m in got]
    check(kinds[:1] == ["hello"] and got[0].get("game") == "gng-recomp" and not got[0]["memory"], "hello")
    live = [m["name"] for m in got if m["t"] == "event" and not m.get("earlier")]
    check(sorted(live) == sorted(events), "events, once each: %s" % (set(live) ^ set(events)))
    check(not any(m.get("earlier") for m in got), "there was nothing from before")
    casual = [m["reason"] for m in got if m["t"] == "casual"]
    check(casual == ["cheats"], "Casual, once and because of the cheats: %s" % casual)
    boards = [m["id"] for m in got if m["t"] == "lboard"]
    check(set(boards) == {b["id"] for b in lst["leaderboards"]}, "both leaderboards: %s" % set(boards))
    check(any(m["t"] == "lboard" and m["id"] == 1 and m["value"] == 123400 for m in got), "score")
    # nothing with cheats before saying so
    if "casual" in kinds and "cheater" in live:
        at = next(i for i, m in enumerate(got) if m.get("name") == "cheater")
        check(kinds.index("casual") < at, "Casual comes before what is got with cheats")

    # another day: what was already there goes as "earlier", and the records are not sent
    with open(os.path.join(folder, "logros.txt"), encoding="utf-8") as f:
        had = [l.split(";")[1] for l in f if l.startswith("A;")]
    got = run(folder, "only-start")
    check(had and sorted(m["name"] for m in got if m.get("earlier")) == sorted(had), "the ones from before")
    check({m["t"] for m in got} == {"hello", "event"}, "nothing else on starting: %s" % {m["t"] for m in got})

# bootlegs: they work in the game, but nothing goes to the launcher
with tempfile.TemporaryDirectory() as folder:
    got = run(folder, version="gngblita")
    check(os.path.getsize(os.path.join(folder, "logros.txt")) > 200, "the file of a bootleg")
    check({m["t"] for m in got} <= {"hello", "casual"}, "nothing from a bootleg: %s" % {m["t"] for m in got})
    got = run(folder, "only-start", version="gngblita")
    check([m["t"] for m in got] == ["hello"], "nor as something from before")

print("Launcher:", "FAILED" if bad else "ok")
sys.exit(1 if bad else 0)
