"""
dis_main.py - Desensamblado del programa principal (6809) de Ghosts'n Goblins.

Hace un "descenso recursivo": empieza en los vectores de interrupción
(RESET, IRQ...) y sigue cada salto y llamada. Lo que alcanza es CÓDIGO;
lo que no, se trata como DATOS (o código aún no descubierto).

    python3 tools/dis_main.py roms/gngb.zip out/dis/ [out/trace_unique.log]

El tercer argumento (opcional) es una traza de MAME: cada dirección que el
juego ejecutó de verdad se añade como punto de partida del análisis.

Genera:
    out/dis/fijo.asm      ROM fija 6000-ffff
    out/dis/banco_N.asm   cada página de la ventana 4000-5fff
    out/dis/resumen.txt   estadísticas y saltos que no se pueden seguir sin ejecutar
    out/dis/code.json     direcciones de código (lo usará el recompilador)

Lo que este análisis no puede resolver (saltos indirectos tipo 'jmp [a,x]'
y saltos a la ventana de banco sin saber qué banco hay puesto) lo
completaremos con trazas de ejecución de MAME.
"""
import json
import os
import sys
from collections import defaultdict

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from gng_rom import load_regions  # noqa: E402
from m6809 import decode, EXT, IDX, IMM8, IMM16  # noqa: E402

VECTORS = {0xFFF2: "SWI3", 0xFFF4: "SWI2", 0xFFF6: "FIRQ", 0xFFF8: "IRQ",
           0xFFFA: "SWI", 0xFFFC: "NMI", 0xFFFE: "RESET"}
BANK_REG = 0x3E00
NBANKS = 5   # ⚠ páginas 0-3 en gg5, página 4 = primera mitad de gg4 (ver docs/HARDWARE.md)

IO_NAMES = {
    0x3000: "IN_SYSTEM", 0x3001: "IN_P1", 0x3002: "IN_P2", 0x3003: "DSW1",
    0x3004: "DSW2", 0x3A00: "SOUND_CMD", 0x3B08: "BG_SCROLLX_LO",
    0x3B09: "BG_SCROLLX_HI", 0x3B0A: "BG_SCROLLY_LO", 0x3B0B: "BG_SCROLLY_HI",
    0x3C00: "WATCHDOG", 0x3D00: "FLIPSCREEN", 0x3E00: "BANK_SELECT",
}


class Memory:
    def __init__(self, maincpu):
        self.rom = maincpu

    def read(self, addr, bank):
        addr &= 0xFFFF
        if addr >= 0x6000:
            return self.rom[addr]
        if 0x4000 <= addr < 0x6000:
            if bank is None:
                return None
            if bank == 4:
                return self.rom[addr]                    # gg4, primera mitad
            return self.rom[0x10000 + bank * 0x2000 + (addr - 0x4000)]
        return None                                      # RAM / E/S

    def word(self, addr):
        return self.rom[addr] << 8 | self.rom[addr + 1]


def key(addr, bank):
    return (bank if 0x4000 <= addr < 0x6000 else None, addr)


NO_WRITE_PREFIX = ("st", "cmp", "bit", "tst", "jmp", "jsr")


def written_regs(ins):
    """Registros que modifica una instrucción (aproximado, para seguir constantes)."""
    m = ins.mnem
    if ins.is_branch or m in ("nop", "sync", "orcc", "andcc", "cwai", "rts", "rti",
                              "swi", "swi2", "swi3") or m.startswith(NO_WRITE_PREFIX):
        regs = set()
    elif m == "mul":
        regs = {"a", "b"}
    elif m in ("sex", "daa"):
        regs = {"a"}
    elif m == "abx":
        regs = {"x"}
    elif m == "tfr":
        regs = {ins.regs[1]}
    elif m == "exg":
        regs = set(ins.regs)
    elif m in ("puls", "pulu"):
        regs = set(ins.regs)
    elif m.endswith("d"):
        regs = {"a", "b"}
    else:
        regs = {m[-1]}
    if "d" in regs:
        regs |= {"a", "b"}
    if ins.idx is not None and ins.idx.kind in ("inc1", "inc2", "dec1", "dec2"):
        regs.add(ins.idx.reg)
    return regs


class Analyzer:
    """Descenso recursivo siguiendo también el banco puesto en la ventana 4000-5fff.
    'mapped' = página de banco que sabemos que está puesta (None = desconocida)."""

    def __init__(self, mem, bounds=frozenset()):
        self.mem = mem
        self.bounds = bounds               # direcciones donde termina cualquier tabla
        self.code = {}                     # (banco, dir) -> Ins
        self.labels = defaultdict(set)     # (banco, dir) -> {"sub", "loc", ...}
        self.tables = {}                   # (banco, dir_tabla) -> nº de entradas
        self.unresolved = []               # (clave, texto)
        self.bank_unknown = defaultdict(set)   # dir en ventana -> {origen}
        self.bank_writes = []
        self.bad = []
        self.visited = set()

    def add_label(self, addr, mapped, kind):
        if 0x4000 <= addr < 0x6000 and mapped is None:
            return
        self.labels[key(addr, mapped)].add(kind)

    def run(self, start, mapped, label):
        self.add_label(start, mapped, label)
        todo = [(start, mapped)]
        while todo:
            addr, mapped = todo.pop()
            consts = {}                     # registro -> valor constante conocido
            history = []                    # instrucciones del bloque actual
            while True:
                if (addr, mapped) in self.visited:
                    break
                self.visited.add((addr, mapped))
                if 0x4000 <= addr < 0x6000 and mapped is None:
                    self.bank_unknown[addr].add(f"{history[-1].addr:04x}" if history else "?")
                    break
                if self.mem.read(addr, mapped) is None:
                    self.unresolved.append((key(addr, mapped), f"ejecución en RAM/E-S {addr:04x}"))
                    break
                k = key(addr, mapped)
                ins = decode(lambda a: self.mem.read(a, mapped) or 0, addr)
                if ins is None:
                    self.bad.append(k)
                    break
                self.code[k] = ins
                history.append(ins)

                # --- seguimiento de constantes y del banco ---
                if ins.mode == EXT and ins.value == BANK_REG and ins.mnem in ("sta", "stb"):
                    mapped = consts.get(ins.mnem[-1])
                    self.bank_writes.append((k, ins, mapped))
                for r in written_regs(ins):
                    consts.pop(r, None)
                if ins.mnem.startswith("ld") and ins.mode in (IMM8, IMM16):
                    consts[ins.mnem[2:]] = ins.value
                elif ins.mnem in ("clra", "clrb"):
                    consts[ins.mnem[-1]] = 0

                # --- destinos ---
                tgt = self.static_target(ins)
                if tgt is not None:
                    self.add_label(tgt, mapped, "sub" if ins.is_call else "loc")
                    todo.append((tgt, mapped))
                elif ins.mnem in ("jmp", "jsr"):
                    if not self.jump_table(ins, history, consts, mapped, todo):
                        self.unresolved.append((k, ins.text()))

                # Patrón "ldy #retorno ; jmp rutina": la rutina vuelve con jmp ,y
                if ins.mnem == "jmp" and ins.mode == EXT and len(history) > 1:
                    prev = history[-2]
                    if prev.mnem == "ldy" and prev.mode == IMM16 \
                            and prev.value >= 0x6000:
                        self.add_label(prev.value, None, "loc")
                        todo.append((prev.value, None))

                if ins.ends_flow:
                    break
                if ins.is_call:             # tras una llamada no sabemos qué cambió
                    consts.clear()
                    mapped = None if not (0x4000 <= addr < 0x6000) else mapped
                addr = (addr + ins.size) & 0xFFFF

    def jump_table(self, ins, history, consts, mapped, todo):
        """jmp/jsr [acc,reg] con reg = constante conocida -> tabla de direcciones."""
        idx = ins.idx
        if ins.mode != IDX or not idx.indirect or idx.kind != "acc" or idx.reg not in consts:
            return False
        table = consts[idx.reg]
        count = None
        shifted = False
        for h in reversed(history[:-1]):          # buscamos 'andb #máscara'
            if h.mnem in ("asl" + idx.acc, "lsl" + idx.acc):
                shifted = True
            if h.mnem == "and" + idx.acc and h.mode == IMM8:
                m = h.value if not shifted else h.value << 1
                count = (m >> 1) + 1 if idx.acc in "ab" else None
                break
        limit = count or 128
        n = 0
        lowest = 0x10000          # una tabla no puede pisar la rutina más baja a la que apunta
        while n < limit:
            ta = table + 2 * n
            if ta >= lowest:
                break
            if self.mem.read(ta, mapped) is None or key(ta, mapped) in self.code:
                break
            if n and key(ta, mapped) in self.bounds:
                break
            entry = self.mem.read(ta, mapped) << 8 | self.mem.read(ta + 1, mapped)
            if entry < 0x4000 and count is None:
                break
            if entry > table:
                lowest = min(lowest, entry)
            if entry >= 0x4000:
                self.add_label(entry, mapped, "sub" if ins.is_call else "loc")
                todo.append((entry, mapped))
            n += 1
        if n:
            self.tables[key(table, mapped)] = n
        return n > 0

    @staticmethod
    def static_target(ins):
        if ins.is_branch:
            return None if ins.mnem in ("brn", "lbrn") else ins.target
        if ins.mnem in ("jmp", "jsr"):
            if ins.mode == EXT:
                return ins.value
            if ins.mode == IDX and ins.idx.kind == "pcr" and not ins.idx.indirect:
                return (ins.addr + ins.size + ins.idx.offset) & 0xFFFF
        return None


def operand_comment(ins):
    if ins.mode == EXT and ins.value in IO_NAMES:
        return IO_NAMES[ins.value]
    if ins.mode == EXT and 0x1E00 <= ins.value < 0x2000:
        return "RAM sprites"
    if ins.mode == EXT and 0x2000 <= ins.value < 0x2800:
        return "VRAM texto"
    if ins.mode == EXT and 0x2800 <= ins.value < 0x3000:
        return "VRAM fondo"
    if ins.mode == EXT and 0x3800 <= ins.value < 0x3A00:
        return "paleta"
    return ""


def listing(an, mem, lo, hi, bank, title):
    out = [f"; {title}", f"; {lo:04x}-{hi - 1:04x}", ""]
    a = lo
    data = []

    def flush():
        if data:
            for i in range(0, len(data), 8):
                chunk = data[i:i + 8]
                out.append(f"{chunk[0][0]:04x}:            fcb   " +
                           ",".join(f"${b:02x}" for _, b in chunk))
            data.clear()

    while a < hi:
        k = key(a, bank)
        if k in an.tables and an.tables[k]:
            flush()
            out.append("")
            out.append(f"TABLA_{a:04x}:")
            for i in range(an.tables[k]):
                w = mem.read(a, bank) << 8 | mem.read(a + 1, bank)
                out.append(f"{a:04x}: {mem.read(a, bank):02x} {mem.read(a + 1, bank):02x}"
                           f"          fdb   ${w:04x}")
                a += 2
            continue
        ins = an.code.get(k)
        if ins is None:
            data.append((a, mem.read(a, bank)))
            a += 1
            continue
        flush()
        lab = an.labels.get(k)
        if lab:
            vec = [VECTORS[v] for v in VECTORS if mem.word(v) == a and bank is None]
            name = ("SUB_" if "sub" in lab else "L_") + f"{a:04x}"
            out.append("")
            out.append(f"{name}:" + (f"   ; <- vector {', '.join(vec)}" if vec else ""))
        hexb = " ".join(f"{b:02x}" for b in ins.raw)
        com = operand_comment(ins)
        out.append(f"{a:04x}: {hexb:<14s} {ins.text():<22s}" + (f"; {com}" if com else ""))
        a += ins.size
    flush()
    return "\n".join(out) + "\n"


SYNONYMS = {"lsl": "asl", "bhs": "bcc", "blo": "bcs", "lbhs": "lbcc", "lblo": "lbcs"}


def norm_mnem(m):
    m = m.lower()
    for a, b in SYNONYMS.items():
        if m == a or (m.startswith(a) and m[len(a):] in ("a", "b")):
            return b + m[len(a):]
    return m


def read_trace(path, mem):
    """Lee una traza de MAME ('PC: instrucción') y devuelve [(dir, banco)].
    Para la ventana 4000-5fff, el banco es aquel cuya instrucción coincide
    EXACTAMENTE (mnemónico y operandos) con la que escribió MAME."""
    import re
    from m6809 import canon
    pat = re.compile(r"^\s*([0-9A-Fa-f]{4}):\s+(.+?)\s*$")
    seen = set()
    seeds = []
    for line in open(path, errors="replace"):
        mt = pat.match(line)
        if not mt:
            continue
        addr = int(mt.group(1), 16)
        mnem = canon(mt.group(2))
        if (addr, mnem) in seen:
            continue
        seen.add((addr, mnem))
        if addr >= 0x6000:
            seeds.append((addr, None))
        elif 0x4000 <= addr < 0x6000:
            # ¿En qué banco estaba? El que decodifique la misma instrucción
            for bank in range(NBANKS):
                ins = decode(lambda a: mem.read(a, bank) or 0, addr)
                if ins and canon(ins.text()) == mnem:
                    seeds.append((addr, bank))
    return seeds


def main():
    if len(sys.argv) not in (3, 4):
        print(__doc__)
        sys.exit(1)
    rom, outdir = sys.argv[1], sys.argv[2]
    trace = sys.argv[3] if len(sys.argv) == 4 else None
    os.makedirs(outdir, exist_ok=True)
    mem = Memory(load_regions(rom)["maincpu"])

    # Varias pasadas: en cada una, las tablas terminan donde empieza otra tabla
    # o código encontrado en la pasada anterior. Repetimos hasta que no cambie.
    bounds = frozenset()
    for pasada in range(1, 2):   # (una pasada: la regla de 'tabla antes de su primera rutina' basta)
        an = Analyzer(mem, bounds)
        for vec, name in VECTORS.items():
            tgt = mem.word(vec)
            if tgt >= 0x6000:
                an.run(tgt, None, name)
        if trace:
            seeds = read_trace(trace, mem)
            print(f"traza: {len(seeds)} direcciones ejecutadas distintas")
            for addr, bank in seeds:
                an.run(addr, bank, "traza")
        new = frozenset(an.tables) | frozenset(an.code) | frozenset(an.labels)
        print(f"pasada {pasada}: {len(an.code)} instrucciones, {len(an.tables)} tablas, "
              f"{len(an.bad)} opcodes inválidos")
        if new == bounds:
            break
        bounds = new

    with open(f"{outdir}/fijo.asm", "w") as f:
        f.write(listing(an, mem, 0x6000, 0x10000, None, "ROM fija"))

    fixed_bytes = sum(i.size for (b, a), i in an.code.items() if b is None)
    lines = ["Ghosts'n Goblins - desensamblado del 6809 (análisis estático)", ""]
    lines.append("Vectores:")
    for vec, name in sorted(VECTORS.items()):
        lines.append(f"  {name:5s} -> {mem.word(vec):04x}")
    lines.append("")
    bank_bytes = sum(i.size for (b, a), i in an.code.items() if b is not None)
    lines.append(f"Código encontrado en bancos: {bank_bytes} de {NBANKS * 0x2000} bytes")
    lines.append(f"Código encontrado en ROM fija: {fixed_bytes} de {0xA000} bytes "
                 f"({100 * fixed_bytes / 0xA000:.1f}%)")
    lines.append(f"Instrucciones decodificadas: {len(an.code)}")
    lines.append(f"Opcodes inválidos alcanzados: {len(an.bad)} "
                 + " ".join(f"{a:04x}" for _, a in an.bad[:20]))
    lines.append("")
    lines.append(f"Escrituras en el registro de banco ({BANK_REG:04x}): {len(an.bank_writes)}")
    for (b, a), ins, val in an.bank_writes[:40]:
        lines.append(f"  {a:04x}: {ins.text():20s} banco = {val if val is not None else '¿?'}")
    lines.append("")
    covered = {a for (b, a) in an.code if b is not None}
    pending = {t: s for t, s in an.bank_unknown.items() if t not in covered}
    lines.append(f"Saltos a la ventana de banco (4000-5fff) sin saber el banco: {len(pending)}"
                 f" (otros {len(an.bank_unknown) - len(pending)} resueltos por la traza)")
    for t, src in sorted(pending.items())[:60]:
        lines.append(f"  {t:04x}  desde {', '.join(sorted(src))}")
    lines.append("")
    lines.append(f"Tablas de saltos encontradas: {len(an.tables)}")
    for (b, a), n in sorted(an.tables.items(), key=lambda t: t[0][1]):
        lines.append(f"  {a:04x}: {n} entradas" + (f" (banco {b})" if b is not None else ""))
    lines.append("")
    lines.append(f"Saltos indirectos (necesitan trazas): {len(an.unresolved)}")
    for (b, a), txt in an.unresolved[:80]:
        lines.append(f"  {a:04x}: {txt}")
    with open(f"{outdir}/resumen.txt", "w") as f:
        f.write("\n".join(lines) + "\n")

    # Bancos: listado "en bruto" usando lo que se pueda descubrir desde cada inicio conocido
    for bank in range(NBANKS):
        if not trace:   # sin traza, probamos cada entrada desconocida en todos los bancos
            for t in an.bank_unknown:
                an.run(t, bank, "entry")
        with open(f"{outdir}/banco_{bank}.asm", "w") as f:
            f.write(listing(an, mem, 0x4000, 0x6000, bank,
                            f"Ventana de banco, página {bank} (entradas supuestas)"))

    json.dump(sorted([b if b is not None else -1, a] for (b, a) in an.code),
              open(f"{outdir}/code.json", "w"))
    print("\n".join(lines[:12]))
    print(f"... resumen completo en {outdir}/resumen.txt")


if __name__ == "__main__":
    main()
