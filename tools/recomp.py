"""
recomp.py - Recompilador estático 6809 -> C de Ghosts'n Goblins.

Toma el código encontrado por el desensamblador (dis_main.py, opcionalmente
reforzado con una traza de MAME) y escribe build/gng_code.c: una función
enorme con una etiqueta C por cada instrucción del juego.

    python3 tools/recomp.py roms/gngb.zip [out/trace_unique.log]

También escribe build/maincpu.bin (la ROM del 6809 que carga el runtime) y
build/gfx.bin (los gráficos decodificados que usa src/video.c).
Ninguno de los dos ficheros se sube al repositorio: se generan con TU ROM.

Cómo se ejecuta:
  - Saltos con destino fijo en la ROM fija -> 'goto' directo a su etiqueta.
  - Saltos a la ventana de banco (4000-5fff), RTS, RTI y saltos indirectos
    -> 'despacho': se busca la etiqueta en una tabla según la dirección
    (y el banco puesto en ese momento). Si no existe, el runtime se detiene
    diciendo qué dirección falta, para añadirla.
  - Antes de cada instrucción se comprueba si quedan ciclos en este frame
    y si hay una interrupción pendiente.
"""
import os
import sys
from collections import defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gng_rom import load_regions  # noqa: E402
from m6809 import decode, INH, IMM8, IMM16, DIR, IDX, EXT, REL8, REL16, REGS, PSH  # noqa: E402
from dis_main import Analyzer, Memory, VECTORS, NBANKS, read_trace  # noqa: E402

RAM_CODE = (0x1A00, 0x4E, 3, 0x55D1)   # destino, tamaño, banco y origen de la rutina copiada

REG = {"a": "c.a", "b": "c.b", "x": "c.x", "y": "c.y", "u": "c.u", "s": "c.s",
       "dp": "c.dp", "cc": "c.cc"}
BR_COND = {
    "bra": "1", "brn": "0", "bhi": "!(c.cc & (CC_C|CC_Z))", "bls": "(c.cc & (CC_C|CC_Z))",
    "bcc": "!(c.cc & CC_C)", "bcs": "(c.cc & CC_C)", "bne": "!(c.cc & CC_Z)",
    "beq": "(c.cc & CC_Z)", "bvc": "!(c.cc & CC_V)", "bvs": "(c.cc & CC_V)",
    "bpl": "!(c.cc & CC_N)", "bmi": "(c.cc & CC_N)",
    "bge": "!(((c.cc >> 3) ^ (c.cc >> 1)) & 1)", "blt": "(((c.cc >> 3) ^ (c.cc >> 1)) & 1)",
    "bgt": "!((c.cc & CC_Z) || (((c.cc >> 3) ^ (c.cc >> 1)) & 1))",
    "ble": "((c.cc & CC_Z) || (((c.cc >> 3) ^ (c.cc >> 1)) & 1))",
}
ACC8_OPS = ("sub", "cmp", "sbc", "and", "bit", "ld", "st", "eor", "adc", "or", "add")
RMW_OPS = ("neg", "com", "lsr", "ror", "asr", "asl", "rol", "dec", "inc", "tst", "clr")
WIDE = {"subd": ("sub", "d"), "addd": ("add", "d"), "cmpd": ("cmp", "d"), "cmpx": ("cmp", "x"),
        "cmpy": ("cmp", "y"), "cmpu": ("cmp", "u"), "cmps": ("cmp", "s"), "ldd": ("ld", "d"),
        "ldx": ("ld", "x"), "ldy": ("ld", "y"), "ldu": ("ld", "u"), "lds": ("ld", "s"),
        "std": ("st", "d"), "stx": ("st", "x"), "sty": ("st", "y"), "stu": ("st", "u"),
        "sts": ("st", "s")}


def label(key):
    bank, addr = key
    if bank is None:
        return f"L_{addr:04x}"
    if bank == "ram":
        return f"R_{addr:04x}"
    return f"B{bank}_{addr:04x}"


def idx_extra_cycles(idx):
    k = idx.kind
    base = {"off": 0 if idx.size == 1 else (1 if idx.size == 2 else 4), "inc1": 2, "inc2": 3,
            "dec1": 2, "dec2": 3, "acc": 1 if idx.acc in "ab" else 4,
            "pcr": 1 if idx.size == 2 else 5, "ext": 2}[k]
    if k == "off" and idx.size == 1 and idx.offset == 0:
        base = 0
    return base + (3 if idx.indirect and k != "ext" else 0)


def cycles_of(ins):
    """Ciclos aproximados (se afinarán al verificar contra MAME)."""
    m, mode = ins.mnem, ins.mode
    pre = 1 if ins.opcode > 0xFF else 0
    extra = idx_extra_cycles(ins.idx) if mode == IDX else 0
    wide = m in WIDE or m in ("lds", "ldy", "sty", "sts")
    if m in ("jsr",):
        return {DIR: 7, EXT: 8, IDX: 7 + extra}[mode]
    if m == "jmp":
        return {DIR: 3, EXT: 4, IDX: 3 + extra}[mode]
    if m in ("bsr",):
        return 7
    if m == "lbsr":
        return 9
    if m == "lbra":
        return 5
    if mode == REL8:
        return 3
    if mode == REL16:
        return 5 + pre
    if m.startswith("lea"):
        return 4 + extra
    if mode == PSH:
        n = sum(2 if r in ("x", "y", "u", "s", "pc") else 1 for r in ins.regs)
        return 5 + n
    if mode == INH:
        return {"rts": 5, "rti": 6, "mul": 11, "abx": 3, "sync": 4, "swi": 19, "nop": 2,
                "sex": 2, "daa": 2}.get(m, 2)
    if mode == REGS:
        return 6 if m == "tfr" else 8
    if m in ("orcc", "andcc"):
        return 3
    if m == "cwai":
        return 20
    rmw = m in RMW_OPS
    if mode == IMM8:
        return 2
    if mode == IMM16:
        return (4 if m in ("subd", "addd", "cmpd", "cmpx", "cmpy", "cmpu", "cmps") else 3) + pre
    base = {DIR: 4, EXT: 5, IDX: 4 + extra}[mode]
    if rmw:
        base += 2
    if wide:
        base += 1
    return base + pre


class Emitter:
    def __init__(self, code):
        self.code = code                      # {(banco, dir): Ins}
        self.out = []
        self.stats = defaultdict(int)

    def exists(self, key):
        return key in self.code

    def target_key(self, src_bank, tgt):
        """Clave de etiqueta a la que se puede saltar de forma ESTÁTICA, o None."""
        if tgt >= 0x6000:
            k = (None, tgt)
        elif src_bank == "ram" and tgt < 0x3000:
            k = ("ram", tgt)
        else:
            return None                       # ventana de banco o RAM: despacho
        return k if self.exists(k) else None

    def jump(self, src_bank, tgt):
        k = self.target_key(src_bank, tgt)
        if k:
            return f"goto {label(k)};"
        self.stats["saltos dinámicos"] += 1
        return f"{{ c.pc = 0x{tgt:04x}; goto dispatch; }}"

    def ea(self, ins, src_bank):
        """Instrucciones C que dejan la dirección efectiva en 'ea'."""
        if ins.mode == DIR:
            return [f"ea = (uint16_t)((c.dp << 8) | 0x{ins.value:02x});"]
        if ins.mode == EXT:
            return [f"ea = 0x{ins.value:04x};"]
        i = ins.idx
        r = REG.get(i.reg, "")
        nxt = (ins.addr + ins.size) & 0xFFFF
        if i.kind == "off":
            code = [f"ea = (uint16_t)({r} + ({i.offset}));"]
        elif i.kind == "inc1":
            code = [f"ea = {r}; {r} = (uint16_t)({r} + 1);"]
        elif i.kind == "inc2":
            code = [f"ea = {r}; {r} = (uint16_t)({r} + 2);"]
        elif i.kind == "dec1":
            code = [f"{r} = (uint16_t)({r} - 1); ea = {r};"]
        elif i.kind == "dec2":
            code = [f"{r} = (uint16_t)({r} - 2); ea = {r};"]
        elif i.kind == "acc":
            off = {"a": "(int8_t)c.a", "b": "(int8_t)c.b", "d": "D"}[i.acc]
            code = [f"ea = (uint16_t)({r} + {off});"]
        elif i.kind == "pcr":
            code = [f"ea = 0x{(nxt + i.offset) & 0xFFFF:04x};"]
        else:
            code = [f"ea = 0x{i.offset:04x};"]
        if i.indirect:
            code.append("ea = RD16(ea);")
        return code

    def src8(self, ins, src_bank):
        if ins.mode == IMM8:
            return [], f"0x{ins.value:02x}"
        return self.ea(ins, src_bank), "RD8(ea)"

    def src16(self, ins, src_bank):
        if ins.mode == IMM16:
            return [], f"0x{ins.value:04x}"
        return self.ea(ins, src_bank), "RD16(ea)"

    def emit(self, key, ins, next_key):
        bank, addr = key
        nxt = (addr + ins.size) & 0xFFFF
        m, mode = ins.mnem, ins.mode
        L = []
        if m == "sync":
            # SYNC no atiende la IRQ aquí: si llega, se atiende en la instrucción
            # siguiente (así RTI vuelve detrás del SYNC, como en el chip real)
            L.append(f"{label(key)}: if (cycles <= 0) {{ c.pc = 0x{addr:04x}; return; }}"
                     f" dbg_pc = 0x{addr:04x}; cycles -= 4;  /* sync */")
        else:
            L.append(f"{label(key)}: STEP(0x{addr:04x}); cycles -= {cycles_of(ins)};"
                     f"  /* {ins.text()} */")
        body = []
        flow_end = False

        def rget(r):
            return "D" if r == "d" else REG[r]

        def rset(r, v):
            return f"SET_D({v});" if r == "d" else f"{REG[r]} = {v};"

        if m[:-1] in ACC8_OPS and m[-1] in "ab" and m not in WIDE and mode != INH:
            op, r = m[:-1], REG[m[-1]]
            if op == "st":
                body += self.ea(ins, bank) + [f"WR8(ea, {r}); logic8({r});"]
            else:
                pre, v = self.src8(ins, bank)
                body += pre
                body.append({
                    "ld": f"{r} = {v}; logic8({r});",
                    "sub": f"{r} = sub8({r}, {v}, 0);",
                    "sbc": f"{r} = sub8({r}, {v}, c.cc & CC_C);",
                    "cmp": f"sub8({r}, {v}, 0);",
                    "add": f"{r} = add8({r}, {v}, 0);",
                    "adc": f"{r} = add8({r}, {v}, c.cc & CC_C);",
                    "and": f"{r} &= {v}; logic8({r});",
                    "or": f"{r} |= {v}; logic8({r});",
                    "eor": f"{r} ^= {v}; logic8({r});",
                    "bit": f"logic8((uint8_t)({r} & {v}));",
                }[op])
        elif m in WIDE:
            op, r = WIDE[m]
            if op == "st":
                body += self.ea(ins, bank) + [f"WR16(ea, {rget(r)}); logic16({rget(r)});"]
            else:
                pre, v = self.src16(ins, bank)
                body += pre
                if op == "ld":
                    body.append(f"{{ uint16_t t = {v}; {rset(r, 't')} logic16(t); }}")
                elif op == "cmp":
                    body.append(f"sub16({rget(r)}, {v});")
                elif op == "add":
                    body.append(f"{{ uint16_t t = {v}; {rset(r, f'add16({rget(r)}, t)')} }}")
                elif op == "sub":
                    body.append(f"{{ uint16_t t = {v}; {rset(r, f'sub16({rget(r)}, t)')} }}")
        elif m.startswith("lea"):
            r = m[3]
            body += self.ea(ins, bank)
            body.append(f"{REG[r]} = ea;")
            if r in "xy":
                body.append("c.cc &= ~CC_Z; if (!ea) c.cc |= CC_Z;")
        elif m in RMW_OPS and mode != INH:
            body += self.ea(ins, bank)
            if m == "tst":
                body.append("op_tst(RD8(ea));")
            elif m == "clr":
                body.append("WR8(ea, op_clr(0));")
            else:
                body.append(f"WR8(ea, op_{m}(RD8(ea)));")
        elif mode == INH and m[:-1] in RMW_OPS and m[-1] in "ab":
            r = REG[m[-1]]
            body.append(f"{r} = op_{m[:-1]}({r});" if m[:-1] != "tst" else f"op_tst({r});")
        elif m == "jmp":
            if mode == EXT or (mode == IDX and ins.idx.kind == "pcr" and not ins.idx.indirect):
                tgt = ins.value if mode == EXT else (nxt + ins.idx.offset) & 0xFFFF
                body.append(self.jump(bank, tgt))
            else:
                body += self.ea(ins, bank)
                body.append("c.pc = ea; goto dispatch;")
                self.stats["saltos dinámicos"] += 1
            flow_end = True
        elif m == "jsr":
            body += self.ea(ins, bank)
            body.append(f"push16(&c.s, 0x{nxt:04x});")
            if mode == EXT:
                body.append(self.jump(bank, ins.value))
            else:
                body.append("c.pc = ea; goto dispatch;")
                self.stats["saltos dinámicos"] += 1
            flow_end = True
        elif m in ("bsr", "lbsr"):
            body.append(f"push16(&c.s, 0x{nxt:04x});")
            body.append(self.jump(bank, ins.target))
            flow_end = True
        elif mode in (REL8, REL16):
            cond = BR_COND[m[1:] if mode == REL16 and m != "lbra" else ("bra" if m == "lbra" else m)]
            if cond == "1":
                body.append(self.jump(bank, ins.target))
                flow_end = True
            elif cond != "0":
                if mode == REL16:
                    body.append(f"if ({cond}) {{ cycles -= 1; {self.jump(bank, ins.target)} }}")
                else:
                    body.append(f"if ({cond}) {self.jump(bank, ins.target)}")
        elif mode == PSH:
            if m == "pshs":
                body.append(f"op_psh(&c.s, c.u, 0x{ins.value:02x}, 0x{nxt:04x});")
            elif m == "pshu":
                body.append(f"op_psh(&c.u, c.s, 0x{ins.value:02x}, 0x{nxt:04x});")
            elif m == "puls":
                body.append(f"op_pul(&c.s, &c.u, 0x{ins.value:02x});")
            else:
                body.append(f"op_pul(&c.u, &c.s, 0x{ins.value:02x});")
            if m.startswith("pul") and ins.value & 0x80:
                body.append("goto dispatch;")
                flow_end = True
        elif m == "rts":
            body.append("c.pc = pull16(&c.s); goto dispatch;")
            flow_end = True
        elif m == "rti":
            body.append("op_rti(); goto dispatch;")
            flow_end = True
        elif m == "tfr":
            body.append(f"op_tfr(0x{ins.value:02x});")
            if ins.regs[1] == "pc":
                body.append("goto dispatch;")
                flow_end = True
        elif m == "exg":
            body.append(f"c.pc = 0x{nxt:04x}; op_exg(0x{ins.value:02x});")
            if "pc" in ins.regs:
                body.append("goto dispatch;")
                flow_end = True
        elif m == "orcc":
            body.append(f"c.cc |= 0x{ins.value:02x};")
        elif m == "andcc":
            body.append(f"c.cc &= 0x{ins.value:02x};")
        elif m == "abx":
            body.append("c.x = (uint16_t)(c.x + c.b);")
        elif m == "mul":
            body.append("op_mul();")
        elif m == "sex":
            body.append("op_sex();")
        elif m == "daa":
            body.append("op_daa();")
        elif m == "nop":
            pass
        elif m == "sync":
            # Espera a que llegue una interrupción (aunque esté enmascarada)
            body.append(f"if (!irq_line) {{ c.pc = 0x{addr:04x}; cycles = 0; return; }}")
        else:   # cwai, swi, swi2, swi3: este juego no los usa
            body.append(f'fatal("instrucción no soportada ({m})", 0x{addr:04x});')
            flow_end = True
            self.stats["no soportadas"] += 1

        # Escribir en el registro de banco desde código de banco: lo que sigue
        # puede estar ya en otro banco -> despacho
        writes_bank = mode == EXT and ins.value == 0x3E00 and m.startswith("st")
        if not flow_end:
            fall = (bank, nxt) if (bank is not None and 0x4000 <= nxt < 0x6000) or bank == "ram" \
                else (None, nxt)
            if writes_bank and bank not in (None, "ram"):
                body.append(f"c.pc = 0x{nxt:04x}; goto dispatch;")
            elif fall != next_key:
                if fall in self.code:
                    body.append(f"goto {label(fall)};")
                else:
                    body.append(f"c.pc = 0x{nxt:04x}; goto dispatch;")
        L += ["    " + b for b in body]
        self.out += L
        self.stats["instrucciones"] += 1


def collect_code(rom, trace):
    mem = Memory(rom)
    an = Analyzer(mem)
    for vec, name in VECTORS.items():
        tgt = mem.word(vec)
        if tgt >= 0x6000:
            an.run(tgt, None, name)
    if trace:
        for addr, bank in read_trace(trace, mem):
            an.run(addr, bank, "traza")
    code = {}
    for (bank, addr), ins in an.code.items():
        code[(bank, addr)] = ins
    # Rutina que el juego copia a RAM al arrancar (la traducimos desde su origen)
    dst, size, bank, src = RAM_CODE
    src_bytes = [mem.read(src + i, bank) for i in range(size)]
    a = 0
    while a < size:
        ins = decode(lambda x: src_bytes[x - dst] if 0 <= x - dst < size else 0, dst + a)
        if ins is None:
            break
        code[("ram", dst + a)] = ins
        a += ins.size
    return code, an


def main():
    if len(sys.argv) not in (2, 3):
        print(__doc__)
        sys.exit(1)
    regions = load_regions(sys.argv[1])
    rom = regions["maincpu"]
    trace = sys.argv[2] if len(sys.argv) == 3 else None
    os.makedirs("build", exist_ok=True)
    open("build/maincpu.bin", "wb").write(rom)
    # Gráficos ya decodificados (un byte por píxel) para src/video.c
    from extract_gfx import decode_all
    with open("build/gfx.bin", "wb") as f:
        for g in decode_all(regions):
            f.write(g.tobytes())

    code, an = collect_code(rom, trace)
    order = sorted(code, key=lambda k: ({None: -1, "ram": 99}.get(k[0], k[0]), k[1]))
    em = Emitter(code)
    for i, k in enumerate(order):
        em.emit(k, code[k], order[i + 1] if i + 1 < len(order) else None)

    with open("build/gng_code.c", "w") as f:
        f.write("/* GENERADO por tools/recomp.py a partir de la ROM. No editar ni subir a git. */\n")
        f.write('#include "cpu.h"\n#include "runtime.h"\n\n')
        f.write("#define STEP(addr) do { \\\n"
                "    if (cycles <= 0) { c.pc = (addr); return; } \\\n"
                "    if (irq_line && !(c.cc & CC_I)) { c.pc = (addr); take_irq(); goto dispatch; } \\\n"
                "    dbg_pc = (addr); } while (0)\n\n")
        f.write("void cpu_run(int32_t budget) {\n")
        f.write("    static void *tab_fixed[0x10000], *tab_bank[5][0x2000], *tab_ram[0x3000];\n")
        f.write("    static int init = 0;\n    uint16_t ea;\n    (void)ea;\n")
        f.write("    if (!init) {\n        init = 1;\n")
        for k in order:
            bank, addr = k
            if bank is None:
                f.write(f"        tab_fixed[0x{addr:04x}] = &&{label(k)};\n")
            elif bank == "ram":
                f.write(f"        tab_ram[0x{addr:04x}] = &&{label(k)};\n")
            else:
                f.write(f"        tab_bank[{bank}][0x{addr - 0x4000:04x}] = &&{label(k)};\n")
        f.write("    }\n")
        f.write("    cycles += budget;\n")
        f.write("dispatch:\n    {\n        void *t;\n"
                "        if (c.pc >= 0x6000) t = tab_fixed[c.pc];\n"
                "        else if (c.pc >= 0x4000) t = tab_bank[current_bank()][c.pc - 0x4000];\n"
                "        else if (c.pc < 0x3000) t = tab_ram[c.pc];\n"
                "        else t = 0;\n"
                "        if (!t) fatal(\"salto a código no recompilado\", c.pc);\n"
                "        goto *t;\n    }\n")
        for line in em.out:
            f.write(line + "\n")
        f.write("}\n")

    nb = defaultdict(int)
    for b, a in code:
        nb[b] += 1
    print(f"build/gng_code.c: {em.stats['instrucciones']} instrucciones "
          f"(fija {nb[None]}, " + ", ".join(f"banco {b} {nb[b]}" for b in range(NBANKS))
          + f", RAM {nb['ram']}), {em.stats['saltos dinámicos']} saltos dinámicos, "
          f"{em.stats['no soportadas']} no soportadas")


if __name__ == "__main__":
    main()
