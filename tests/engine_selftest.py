#!/usr/bin/env python3
"""Checks that the engine works on this system, without any ROM.

    python3 tests/engine_selftest.py build/engine/gng_headless [WRAPPER...]
    python3 tests/engine_selftest.py build/win/engine/gng_headless.exe wine

It writes a small 6809 program of our own (nothing from the game) as if it were a
version of the game. The engine has to translate it, compile it, run it for 300
frames and leave the memory exactly as expected; then do it again with the code it
saved. The program uses arithmetic with every flag, the stack, indirect jumps, ROM
banks and interrupts. It does not replace the RAM test against MAME, which needs the
real ROM (docs/DEVELOPMENT.md).
"""
import hashlib
import os
import subprocess
import sys
import tempfile

# Same result on Linux x64, Linux arm64 and Windows x64
EXPECTED = "d3b7ce928c80841bd03060011674bca3b1d8c4eb44a4485c67df6fe5978d37b7"


def program():
    rom = bytearray(b"\x12" * 0x18000)              # NOP

    def put(addr, text):
        code = bytes.fromhex(text)
        rom[addr:addr + len(code)] = code
        return addr + len(code)

    at = put(0x8000, """
        1A 50           10 CE 1E 00     86 00  1F 8B    1C EF
    """)                # ORCC #$50; LDS #$1E00; DP = 0; interrupts on
    loop = at
    at = put(at, """
        DC 10  C3 13 57  DD 10  3D  DD 12
        9E 14  30 86  30 01  9F 14
        96 11  98 12  19  99 13  46  97 16  82 27  09 17
        1F A9  D7 18  34 17
        84 3F  10 8E 10 00  31 A6  E8 A4  E7 A4  35 17
        BD 90 00
        96 22  4C  84 03  97 22  B7 3E 00  BD 40 00
    """)                # ADDD, MUL, LEAX, EORA, DAA, ADCA, RORA, SBCA, ROL, PSHS/PULS; a call; a ROM bank
    put(at, "7E %02X %02X" % (loop >> 8, loop & 0xFF))
    put(0x9000, "03 19  6E 9F 90 10")               # COM; JMP [$9010]
    put(0x9010, "90 20")
    put(0x9020, "0C 1A  39")                        # INC; RTS
    put(0xA000, "0C 20  96 20  B7 20 00  3B")       # interrupt: count frames
    for page, offset in enumerate([0x4000, 0x10000, 0x12000, 0x14000, 0x16000]):
        put(offset, "86 %02X 9B 21 97 21 39" % (page * 17 + 1))     # each bank adds its own number
    for vector in range(0xFFF0, 0x10000, 2):
        put(vector, "A0 00")
    put(0xFFFE, "80 00")
    return bytes(rom)


def main():
    if len(sys.argv) < 2:
        print(__doc__)
        return 2
    exe, wrapper = os.path.abspath(sys.argv[1]), sys.argv[2:]
    root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    with tempfile.TemporaryDirectory() as tmp:
        game = os.path.join(tmp, "data", "gngb")
        os.makedirs(game)
        for name, data in (("maincpu.bin", program()), ("audiocpu.bin", bytes(0x8000)),
                           ("gfx.bin", bytes(1024 * (8 * 8 + 16 * 16 + 16 * 16)))):
            with open(os.path.join(game, name), "wb") as f:
                f.write(data)
        env = dict(os.environ, GNG_DATA="data")
        for turn in ("compiling it", "with the saved code"):
            out = os.path.join(tmp, "ram.bin")
            if os.path.exists(out):
                os.remove(out)
            r = subprocess.run(wrapper + [exe, "--ramframes", "1", "300", "ram.bin"], cwd=tmp, env=env,
                               stdout=subprocess.PIPE, stderr=subprocess.STDOUT, timeout=600)
            if r.returncode or not os.path.exists(out):
                sys.stdout.write(r.stdout.decode("utf-8", "replace"))
                print("FAILED %s: exit code %d" % (turn, r.returncode))
                return 1
            with open(out, "rb") as f:
                got = hashlib.sha256(f.read()).hexdigest()
            if got != EXPECTED:
                print("FAILED %s: the memory is not as expected\n  %s" % (turn, got))
                return 1
            saved = os.listdir(os.path.join(tmp, "data", "code"))
            print("ok, %s (%s)" % (turn, ", ".join(saved)))
    return 0


if __name__ == "__main__":
    sys.exit(main())
