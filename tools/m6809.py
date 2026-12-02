"""
m6809.py - Decodificador de instrucciones del Motorola 6809.

Es la pieza base del proyecto: el desensamblador lo usa para listar el código
y el recompilador (fase 3) lo usará para traducir cada instrucción a C.

    from m6809 import decode
    ins = decode(lambda a: memoria[a], 0x8000)
    print(ins.addr, ins.size, ins.text())
"""
from dataclasses import dataclass, field

# Modos de direccionamiento
INH, IMM8, IMM16, DIR, IDX, EXT, REL8, REL16, REGS, PSH = (
    "inh", "imm8", "imm16", "dir", "idx", "ext", "rel8", "rel16", "regs", "psh")

OPS = {}  # (pagina, opcode) -> (mnemonico, modo)


def _def(page, op, mnem, mode):
    OPS[(page, op)] = (mnem, mode)


# --- Página 0 ---------------------------------------------------------------
_rmw = ["neg", None, None, "com", "lsr", None, "ror", "asr",
        "asl", "rol", "dec", None, "inc", "tst", "jmp", "clr"]
for i, m in enumerate(_rmw):
    if m:
        _def(0, 0x00 + i, m, DIR)
        _def(0, 0x60 + i, m, IDX)
        _def(0, 0x70 + i, m, EXT)
        if m != "jmp":
            _def(0, 0x40 + i, m + "a", INH)
            _def(0, 0x50 + i, m + "b", INH)

for op, m, mode in [
        (0x12, "nop", INH), (0x13, "sync", INH), (0x16, "lbra", REL16),
        (0x17, "lbsr", REL16), (0x19, "daa", INH), (0x1A, "orcc", IMM8),
        (0x1C, "andcc", IMM8), (0x1D, "sex", INH), (0x1E, "exg", REGS),
        (0x1F, "tfr", REGS), (0x30, "leax", IDX), (0x31, "leay", IDX),
        (0x32, "leas", IDX), (0x33, "leau", IDX), (0x34, "pshs", PSH),
        (0x35, "puls", PSH), (0x36, "pshu", PSH), (0x37, "pulu", PSH),
        (0x39, "rts", INH), (0x3A, "abx", INH), (0x3B, "rti", INH),
        (0x3C, "cwai", IMM8), (0x3D, "mul", INH), (0x3F, "swi", INH),
        (0x8D, "bsr", REL8)]:
    _def(0, op, m, mode)

BRANCHES = ["bra", "brn", "bhi", "bls", "bcc", "bcs", "bne", "beq",
            "bvc", "bvs", "bpl", "bmi", "bge", "blt", "bgt", "ble"]
for i, m in enumerate(BRANCHES):
    _def(0, 0x20 + i, m, REL8)
    if i:  # lbra está en la página 0 (0x16); el resto en la página 0x10
        _def(0x10, 0x20 + i, "l" + m, REL16)

# Grupo A (0x80-0xBF) y grupo B (0xC0-0xFF)
_ga = ["suba", "cmpa", "sbca", "subd", "anda", "bita", "lda", "sta",
       "eora", "adca", "ora", "adda", "cmpx", "jsr", "ldx", "stx"]
_gb = ["subb", "cmpb", "sbcb", "addd", "andb", "bitb", "ldb", "stb",
       "eorb", "adcb", "orb", "addb", "ldd", "std", "ldu", "stu"]
_wide = {"subd", "cmpx", "ldx", "addd", "ldd", "ldu"}
for base, names in ((0x80, _ga), (0xC0, _gb)):
    for i, m in enumerate(names):
        for j, mode in enumerate((None, DIR, IDX, EXT)):
            op = base + j * 0x10 + i
            if mode is None:  # inmediato
                if m in ("sta", "stx", "stb", "std", "stu", "jsr"):
                    continue
                mode = IMM16 if m in _wide else IMM8
            _def(0, op, m, mode)

# --- Páginas 0x10 y 0x11 ------------------------------------------------------
_def(0x10, 0x3F, "swi2", INH)
_def(0x11, 0x3F, "swi3", INH)
for page, i, m in [(0x10, 0x3, "cmpd"), (0x10, 0xC, "cmpy"), (0x10, 0xE, "ldy"),
                   (0x10, 0xF, "sty"), (0x11, 0x3, "cmpu"), (0x11, 0xC, "cmps")]:
    for j, mode in enumerate((IMM16, DIR, IDX, EXT)):
        if mode == IMM16 and m == "sty":
            continue
        _def(page, 0x80 + j * 0x10 + i, m, mode)
for j, mode in enumerate((IMM16, DIR, IDX, EXT)):
    if mode != IMM16:
        _def(0x10, 0xC0 + j * 0x10 + 0xF, "sts", mode)
    _def(0x10, 0xC0 + j * 0x10 + 0xE, "lds", mode)

IDX_REGS = ["x", "y", "u", "s"]
TFR_REGS = {0: "d", 1: "x", 2: "y", 3: "u", 4: "s", 5: "pc", 8: "a", 9: "b",
            10: "cc", 11: "dp"}
PSH_BITS = ["cc", "a", "b", "dp", "x", "y", None, "pc"]  # bit 6 = s o u


def s8(v):
    return v - 0x100 if v & 0x80 else v


def s16(v):
    return v - 0x10000 if v & 0x8000 else v


@dataclass
class Idx:
    """Operando indexado ya decodificado."""
    kind: str            # "off", "inc1", "inc2", "dec1", "dec2", "acc", "pcr", "ext"
    reg: str = ""        # x/y/u/s, o "pc"
    offset: int = 0      # desplazamiento con signo, o dirección para "ext"
    acc: str = ""        # a/b/d para kind == "acc"
    indirect: bool = False
    size: int = 1        # bytes que ocupa (postbyte + extensión)
    short5: bool = False  # desplazamiento de 5 bits dentro del postbyte (1 ciclo extra;
                          # ",R" sin desplazamiento no cuesta nada)

    def text(self, next_pc):
        if self.kind == "off":
            t = f"{self.offset},{self.reg}" if self.offset else f",{self.reg}"
        elif self.kind == "inc1":
            t = f",{self.reg}+"
        elif self.kind == "inc2":
            t = f",{self.reg}++"
        elif self.kind == "dec1":
            t = f",-{self.reg}"
        elif self.kind == "dec2":
            t = f",--{self.reg}"
        elif self.kind == "acc":
            t = f"{self.acc},{self.reg}"
        elif self.kind == "pcr":
            t = f"${(next_pc + self.offset) & 0xFFFF:04x},pcr"
        else:
            t = f"${self.offset:04x}"
        return f"[{t}]" if self.indirect else t


def decode_idx(read, a):
    pb = read(a)
    reg = IDX_REGS[(pb >> 5) & 3]
    if not pb & 0x80:
        return Idx("off", reg, s8((pb & 0x1F) << 3) >> 3, size=1, short5=True)
    ind = bool(pb & 0x10)
    lo = pb & 0x0F
    if lo in (0x0, 0x2) and ind:
        return None   # [,R+] y [,-R] no existen en el 6809
    if lo == 0x0:
        return Idx("inc1", reg, indirect=ind)
    if lo == 0x1:
        return Idx("inc2", reg, indirect=ind)
    if lo == 0x2:
        return Idx("dec1", reg, indirect=ind)
    if lo == 0x3:
        return Idx("dec2", reg, indirect=ind)
    if lo == 0x4:
        return Idx("off", reg, 0, indirect=ind)
    if lo == 0x5:
        return Idx("acc", reg, acc="b", indirect=ind)
    if lo == 0x6:
        return Idx("acc", reg, acc="a", indirect=ind)
    if lo == 0x8:
        return Idx("off", reg, s8(read(a + 1)), indirect=ind, size=2)
    if lo == 0x9:
        return Idx("off", reg, s16(read(a + 1) << 8 | read(a + 2)), indirect=ind, size=3)
    if lo == 0xB:
        return Idx("acc", reg, acc="d", indirect=ind)
    if lo == 0xC:
        return Idx("pcr", "pc", s8(read(a + 1)), indirect=ind, size=2)
    if lo == 0xD:
        return Idx("pcr", "pc", s16(read(a + 1) << 8 | read(a + 2)), indirect=ind, size=3)
    if lo == 0xF:
        return Idx("ext", "", read(a + 1) << 8 | read(a + 2), indirect=True, size=3)
    return None  # postbyte ilegal (0x7, 0xA, 0xE)


@dataclass
class Ins:
    addr: int
    size: int
    mnem: str
    mode: str
    opcode: int = 0          # opcode con página: 0x10xx / 0x11xx / 0xxx
    value: int = 0           # inmediato, dirección (dir/ext) o postbyte
    target: int = None       # destino de saltos relativos
    idx: Idx = None
    regs: list = field(default_factory=list)
    raw: bytes = b""

    def text(self):
        m, mode = self.mnem, self.mode
        if mode == INH:
            return m
        if mode == IMM8:
            return f"{m:6s}#${self.value:02x}"
        if mode == IMM16:
            return f"{m:6s}#${self.value:04x}"
        if mode == DIR:
            return f"{m:6s}<${self.value:02x}"
        if mode == EXT:
            return f"{m:6s}${self.value:04x}"
        if mode in (REL8, REL16):
            return f"{m:6s}${self.target:04x}"
        if mode == IDX:
            return f"{m:6s}{self.idx.text(self.addr + self.size)}"
        return f"{m:6s}{','.join(self.regs)}"

    # Clasificación para el análisis de flujo
    @property
    def ends_flow(self):
        """True si la ejecución no continúa en la instrucción siguiente."""
        if self.mnem in ("bra", "lbra", "jmp", "rts", "rti"):
            return True
        if self.mnem in ("puls", "pulu") and "pc" in self.regs:
            return True
        return False

    @property
    def is_call(self):
        return self.mnem in ("jsr", "bsr", "lbsr")

    @property
    def is_branch(self):
        return self.mode in (REL8, REL16)


def decode(read, addr):
    """Decodifica la instrucción en 'addr'. 'read(a)' devuelve un byte.
    Devuelve Ins, o None si el opcode no es válido."""
    a = addr
    op = read(a)
    page = 0
    if op in (0x10, 0x11):
        page, op = op, read(a + 1)
        a += 1
        # 0x10/0x11 encadenados son legales en el chip, pero nunca en código real
    a += 1
    entry = OPS.get((page, op))
    if entry is None:
        return None
    mnem, mode = entry
    ins = Ins(addr, 0, mnem, mode, opcode=(page << 8) | op)
    if mode == INH:
        pass
    elif mode in (IMM8, DIR):
        ins.value = read(a)
        a += 1
    elif mode in (IMM16, EXT):
        ins.value = read(a) << 8 | read(a + 1)
        a += 2
    elif mode == REL8:
        off = s8(read(a))
        a += 1
        ins.target = (a + off) & 0xFFFF
    elif mode == REL16:
        off = s16(read(a) << 8 | read(a + 1))
        a += 2
        ins.target = (a + off) & 0xFFFF
    elif mode == IDX:
        ins.idx = decode_idx(read, a)
        if ins.idx is None:
            return None
        a += ins.idx.size
    elif mode == REGS:
        pb = read(a)
        a += 1
        ins.value = pb
        r1, r2 = TFR_REGS.get(pb >> 4), TFR_REGS.get(pb & 15)
        if r1 is None or r2 is None:
            return None
        ins.regs = [r1, r2]
    elif mode == PSH:
        pb = read(a)
        a += 1
        ins.value = pb
        other = "u" if mnem.endswith("s") else "s"
        regs = []
        for bit in (7, 6, 5, 4, 3, 2, 1, 0):   # orden en que se apilan
            if pb & (1 << bit):
                regs.append(other if bit == 6 else PSH_BITS[bit])
        ins.regs = regs
    ins.size = a - addr
    ins.raw = bytes(read(addr + i) for i in range(ins.size))
    return ins


def canon(text):
    """Forma canónica de una instrucción para comparar con MAME:
    minúsculas, sin espacios, números en decimal, PSH/PUL como conjunto
    (MAME escribe D donde nosotros escribimos A,B)."""
    import re
    t = text.strip().lower()
    parts = t.split(None, 1)
    mnem = parts[0]
    ops = parts[1].replace(" ", "") if len(parts) > 1 else ""
    if mnem in ("pshs", "puls", "pshu", "pulu"):
        regs = set()
        for r in ops.split(","):
            regs |= {"a", "b"} if r == "d" else {r}
        return mnem + " " + ",".join(sorted(regs))
    ops = ops.replace(">", "")             # MAME marca así el extendido forzado
    ops = re.sub(r"(-?)\$([0-9a-f]+)", lambda m: str(int(m.group(1) + m.group(2), 16)), ops)
    ops = re.sub(r"(^|[\[,#<])\+?0+(\d)", r"\1\2", ops)
    return mnem + " " + ops
