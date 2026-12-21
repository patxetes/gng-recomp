/*
 * recomp.c - Static 6809 -> C recompiler.
 *
 * C version of tools/recomp.py: it writes the same files, byte for byte
 * (tools/check_prepare.py checks it).
 *
 * One instruction is translated at EVERY ROM address where one can be decoded,
 * whether or not the game is known to run it, so no jump can ever land on
 * untranslated code. That is why, unlike the Python tools, this needs no
 * control-flow analysis: it would only find code that is already covered.
 *
 * How the generated code runs:
 *  - Jumps to a fixed address in the fixed ROM are a plain 'goto'.
 *  - Jumps into the bank window (4000-5fff), RTS, RTI and indirect jumps go
 *    through 'dispatch', which looks the label up in a table by address (and
 *    by the bank selected at that moment).
 *  - Before each instruction it checks whether there are cycles left in this
 *    frame and whether an interrupt is pending.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "m6809.h"
#include "recomp.h"
#include "strbuf.h"

/* Where an address lives: one of the 5 pages of the bank window, the fixed ROM or RAM */
enum { NBANKS = 5, SP_FIXED = NBANKS, SP_RAM, NSPACES };

#define RAM_DST  0x1A00         /* routine copied to RAM: destination, size and source bank */
#define RAM_SIZE 0x4E
#define RAM_BANK 3
#define BANK_REG 0x3E00
#define NO_CHUNK 255
#define MAX_INS  (0xA000 + NBANKS * 0x2000 + RAM_SIZE)

typedef struct { uint8_t space; m6809_ins_t ins; } entry_t;

typedef struct {
    const uint8_t *rom;
    const char *prefix;
    const recomp_hook_t *hooks;
    entry_t *code;                      /* in output order: fixed ROM, banks, RAM */
    int n;
    uint8_t owner[NSPACES][0x10000];    /* chunk that holds each address */
    int chunk;                          /* the one being written */
    strbuf_t out;
    recomp_stats_t st;
} gen_t;

/* ---- reading the ROM ---- */

typedef struct { const uint8_t *rom; int bank; } rom_ctx_t;     /* bank -1: none selected */

static uint8_t rom_read(void *ctx, int addr) {
    const rom_ctx_t *r = ctx;
    addr &= 0xFFFF;
    if (addr >= 0x6000) return r->rom[addr];
    if (addr < 0x4000 || r->bank < 0) return 0;
    if (r->bank == 4) return r->rom[addr];              /* first half of gg4 */
    return r->rom[0x10000 + r->bank * 0x2000 + (addr - 0x4000)];
}

typedef struct { uint8_t b[RAM_SIZE]; } ram_ctx_t;

static uint8_t ram_read(void *ctx, int addr) {
    const ram_ctx_t *r = ctx;
    return addr >= RAM_DST && addr < RAM_DST + RAM_SIZE ? r->b[addr - RAM_DST] : 0;
}

static void collect(gen_t *g, int ram_code) {
    rom_ctx_t rc = { g->rom, -1 };
    entry_t *e = g->code;
    for (int a = 0x6000; a < 0x10000; a++)
        if (m6809_decode(rom_read, &rc, a, &e->ins)) (e++)->space = SP_FIXED;
    for (rc.bank = 0; rc.bank < NBANKS; rc.bank++)
        for (int a = 0x4000; a < 0x6000; a++)
            if (m6809_decode(rom_read, &rc, a, &e->ins)) (e++)->space = (uint8_t)rc.bank;
    if (ram_code >= 0) {
        ram_ctx_t ram;
        rc.bank = RAM_BANK;
        for (int i = 0; i < RAM_SIZE; i++) ram.b[i] = rom_read(&rc, ram_code + i);
        for (int a = 0; a < RAM_SIZE; ) {
            if (!m6809_decode(ram_read, &ram, RAM_DST + a, &e->ins)) break;
            a += e->ins.size;
            (e++)->space = SP_RAM;
        }
    }
    g->n = (int)(e - g->code);
}

/* ---- names ---- */

typedef struct { char s[12]; } label_t;

static label_t label(int space, int addr) {
    label_t l;
    if (space == SP_FIXED) snprintf(l.s, sizeof l.s, "L_%04x", addr & 0xFFFFu);
    else if (space == SP_RAM) snprintf(l.s, sizeof l.s, "R_%04x", addr & 0xFFFFu);
    else snprintf(l.s, sizeof l.s, "B%u_%04x", space & 7u, addr & 0xFFFFu);
    return l;
}

static int is(const char *a, const char *b) { return strcmp(a, b) == 0; }
static int starts(const char *s, const char *p) { return strncmp(s, p, strlen(p)) == 0; }

static const char *reg_name(char r) {
    switch (r) {
    case 'a': return "c.a";  case 'b': return "c.b";
    case 'x': return "c.x";  case 'y': return "c.y";
    case 'u': return "c.u";  case 's': return "c.s";
    case 'd': return "D";
    }
    return "";
}

/* Instructions on 16-bit registers: splits "cmpx" into "cmp" and 'x' */
static int is_wide(const char *m) {
    static const char *const w[] = { "subd", "addd", "cmpd", "cmpx", "cmpy", "cmpu", "cmps",
        "ldd", "ldx", "ldy", "ldu", "lds", "std", "stx", "sty", "stu", "sts" };
    for (size_t i = 0; i < sizeof w / sizeof *w; i++) if (is(m, w[i])) return 1;
    return 0;
}

static int is_arith16(const char *m) {
    return is_wide(m) && !starts(m, "ld") && !starts(m, "st");
}

static int is_rmw(const char *m) {
    static const char *const w[] = { "neg", "com", "lsr", "ror", "asr", "asl", "rol",
        "dec", "inc", "tst", "clr" };
    for (size_t i = 0; i < sizeof w / sizeof *w; i++) if (is(m, w[i])) return 1;
    return 0;
}

static int is_acc8(const char *op) {
    static const char *const w[] = { "sub", "cmp", "sbc", "and", "bit", "ld", "st", "eor",
        "adc", "or", "add" };
    for (size_t i = 0; i < sizeof w / sizeof *w; i++) if (is(op, w[i])) return 1;
    return 0;
}

/* C condition of a branch; "1" always, "0" never */
static const char *branch_cond(const char *m) {
#define LT "(((c.cc >> 3) ^ (c.cc >> 1)) & 1)"
    static const char *const t[][2] = {
        { "bra", "1" }, { "brn", "0" },
        { "bhi", "!(c.cc & (CC_C|CC_Z))" }, { "bls", "(c.cc & (CC_C|CC_Z))" },
        { "bcc", "!(c.cc & CC_C)" }, { "bcs", "(c.cc & CC_C)" },
        { "bne", "!(c.cc & CC_Z)" }, { "beq", "(c.cc & CC_Z)" },
        { "bvc", "!(c.cc & CC_V)" }, { "bvs", "(c.cc & CC_V)" },
        { "bpl", "!(c.cc & CC_N)" }, { "bmi", "(c.cc & CC_N)" },
        { "bge", "!" LT }, { "blt", LT },
        { "bgt", "!((c.cc & CC_Z) || " LT ")" }, { "ble", "((c.cc & CC_Z) || " LT ")" } };
#undef LT
    if (*m == 'l') m++;                 /* long branches: same condition */
    for (size_t i = 0; i < sizeof t / sizeof *t; i++) if (is(m, t[i][0])) return t[i][1];
    return "0";
}

/* ---- cycles (MC6809 manual, checked against MAME frame by frame) ---- */

static int idx_cycles(const m6809_idx_t *x) {
    int base = 0;
    switch (x->kind) {
    case IX_OFF: base = x->short5 ? 1 : x->size == 1 ? 0 : x->size == 2 ? 1 : 4; break;
    case IX_INC1: case IX_DEC1: base = 2; break;
    case IX_INC2: case IX_DEC2: base = 3; break;
    case IX_ACC: base = x->acc == 'd' ? 4 : 1; break;
    case IX_PCR: base = x->size == 2 ? 1 : 5; break;
    case IX_EXT: return 2;
    }
    return base + (x->indirect ? 3 : 0);
}

/* Taken long conditional branches cost 1 more: the generated code subtracts it */
static int cycles_of(const m6809_ins_t *ins) {
    const char *m = ins->mnem;
    int page = ins->opcode > 0xFF;
    int mem = ins->mode == M_DIR ? 0 : ins->mode == M_EXT ? 1
            : ins->mode == M_IDX ? idx_cycles(&ins->idx) : 0;   /* on top of direct mode */
    if (is(m, "jsr")) return 7 + mem;
    if (is(m, "jmp")) return 3 + mem;
    if (is(m, "bsr")) return 7;
    if (is(m, "lbsr")) return 9;
    if (starts(m, "lea")) return 4 + mem;
    if (is(m, "orcc") || is(m, "andcc")) return 3;
    if (is(m, "cwai")) return 20;
    switch (ins->mode) {
    case M_REL8: return 3;
    case M_REL16: return 5;
    case M_PSH: {
        int n = 5;
        for (int i = 0; i < ins->nregs; i++) {
            const char *r = ins->regs[i];
            n += is(r, "x") || is(r, "y") || is(r, "u") || is(r, "s") || is(r, "pc") ? 2 : 1;
        }
        return n;
    }
    case M_INH:
        return is(m, "rts") ? 5 : is(m, "rti") ? 6 : is(m, "mul") ? 11 : is(m, "abx") ? 3
             : is(m, "sync") ? 4 : is(m, "swi") ? 19 : 2;
    case M_REGS: return is(m, "tfr") ? 6 : 8;
    case M_IMM8: return 2;
    case M_IMM16: return (is_arith16(m) ? 4 : 3) + page;
    default: break;
    }
    return 4 + mem + (is_rmw(m) ? 2 : 0) + (is_wide(m) ? 1 : 0) + (is_arith16(m) ? 1 : 0) + page;
}

/* ---- writing the code ---- */

static int in_chunk(const gen_t *g, int space, int addr) {
    return g->owner[space][addr] == g->chunk;
}

#define LINE "    "

/* Text of a jump: 'goto' if the destination is known and in this chunk, else dispatch */
static void put_jump(gen_t *g, int from, int tgt) {
    int space = tgt >= 0x6000 ? SP_FIXED : from == SP_RAM && tgt < 0x3000 ? SP_RAM : -1;
    if (space >= 0 && in_chunk(g, space, tgt))
        sb_printf(&g->out, "goto %s;", label(space, tgt).s);
    else
        sb_printf(&g->out, "{ c.pc = 0x%04x; goto dispatch; }", (unsigned)tgt);
}

/* Lines that leave the effective address in 'ea' */
static void put_ea(gen_t *g, const m6809_ins_t *ins) {
    strbuf_t *o = &g->out;
    if (ins->mode == M_DIR) {
        sb_printf(o, LINE "ea = (uint16_t)((c.dp << 8) | 0x%02x);\n", (unsigned)ins->value);
        return;
    }
    if (ins->mode == M_EXT) {
        sb_printf(o, LINE "ea = 0x%04x;\n", (unsigned)ins->value);
        return;
    }
    const m6809_idx_t *x = &ins->idx;
    const char *r = reg_name(x->reg);
    switch (x->kind) {
    case IX_OFF: sb_printf(o, LINE "ea = (uint16_t)(%s + (%d));\n", r, x->offset); break;
    case IX_INC1: case IX_INC2:
        sb_printf(o, LINE "ea = %s; %s = (uint16_t)(%s + %d);\n", r, r, r, x->kind == IX_INC1 ? 1 : 2);
        break;
    case IX_DEC1: case IX_DEC2:
        sb_printf(o, LINE "%s = (uint16_t)(%s - %d); ea = %s;\n", r, r, x->kind == IX_DEC1 ? 1 : 2, r);
        break;
    case IX_ACC:
        sb_printf(o, LINE "ea = (uint16_t)(%s + %s);\n", r,
                  x->acc == 'a' ? "(int8_t)c.a" : x->acc == 'b' ? "(int8_t)c.b" : "D");
        break;
    case IX_PCR:
        sb_printf(o, LINE "ea = 0x%04x;\n", (unsigned)(ins->addr + ins->size + x->offset) & 0xFFFF);
        break;
    case IX_EXT: sb_printf(o, LINE "ea = 0x%04x;\n", (unsigned)x->offset); break;
    }
    if (x->indirect) sb_puts(o, LINE "ea = RD16(ea);\n");
}

static void put_acc8(gen_t *g, const m6809_ins_t *ins, const char *op, const char *r) {
    strbuf_t *o = &g->out;
    char v[8] = "RD8(ea)";
    if (ins->mode == M_IMM8) snprintf(v, sizeof v, "0x%02x", ins->value & 0xFFu);
    else put_ea(g, ins);
    if (is(op, "st"))       sb_printf(o, LINE "WR8(ea, %s); logic8(%s);\n", r, r);
    else if (is(op, "ld"))  sb_printf(o, LINE "%s = %s; logic8(%s);\n", r, v, r);
    else if (is(op, "sub")) sb_printf(o, LINE "%s = sub8(%s, %s, 0);\n", r, r, v);
    else if (is(op, "sbc")) sb_printf(o, LINE "%s = sub8(%s, %s, c.cc & CC_C);\n", r, r, v);
    else if (is(op, "cmp")) sb_printf(o, LINE "sub8(%s, %s, 0);\n", r, v);
    else if (is(op, "add")) sb_printf(o, LINE "%s = add8(%s, %s, 0);\n", r, r, v);
    else if (is(op, "adc")) sb_printf(o, LINE "%s = add8(%s, %s, c.cc & CC_C);\n", r, r, v);
    else if (is(op, "bit")) sb_printf(o, LINE "logic8((uint8_t)(%s & %s));\n", r, v);
    else sb_printf(o, LINE "%s %s= %s; logic8(%s);\n", r,
                   is(op, "and") ? "&" : is(op, "or") ? "|" : "^", v, r);
}

static void put_wide(gen_t *g, const m6809_ins_t *ins) {
    strbuf_t *o = &g->out;
    const char *m = ins->mnem;
    char reg = m[strlen(m) - 1];
    const char *r = reg_name(reg);
    char v[12] = "RD16(ea)";
    if (ins->mode == M_IMM16) snprintf(v, sizeof v, "0x%04x", ins->value & 0xFFFFu);
    else put_ea(g, ins);
    if (starts(m, "st")) {
        sb_printf(o, LINE "WR16(ea, %s); logic16(%s);\n", r, r);
    } else if (starts(m, "ld")) {
        if (reg == 'd') sb_printf(o, LINE "{ uint16_t t = %s; SET_D(t); logic16(t); }\n", v);
        else sb_printf(o, LINE "{ uint16_t t = %s; %s = t; logic16(t); }\n", v, r);
    } else if (starts(m, "cmp")) {
        sb_printf(o, LINE "sub16(%s, %s);\n", r, v);
    } else {                            /* addd, subd */
        sb_printf(o, LINE "{ uint16_t t = %s; SET_D(%s16(D, t)); }\n", v, starts(m, "add") ? "add" : "sub");
    }
}

/* 'next' is the following instruction in this chunk, or NULL */
static void put_ins(gen_t *g, const entry_t *e, const entry_t *next) {
    const m6809_ins_t *ins = &e->ins;
    const char *m = ins->mnem;
    const m6809_mode_t mode = ins->mode;
    const int space = e->space;
    const unsigned addr = (unsigned)ins->addr, nxt = (addr + (unsigned)ins->size) & 0xFFFF;
    const unsigned val = (unsigned)ins->value;
    strbuf_t *o = &g->out;
    int flow_end = 0;

    char op[6];                         /* mnemonic without its last letter: "lda" -> "ld" */
    size_t len = strlen(m);
    memcpy(op, m, len);
    op[len - 1] = 0;
    const char last = m[len - 1];
    const int on_ab = last == 'a' || last == 'b';

    if (is(m, "sync")) {
        /* SYNC does not take the IRQ here: if one arrives it is taken at the
           next instruction, so RTI comes back after the SYNC, as on the chip */
        sb_printf(o, "%s: if (cycles <= 0) { c.pc = 0x%04x; cpu_stop = 1; return; }"
                  " dbg_pc = 0x%04x; cycles -= 4;  /* sync */\n", label(space, ins->addr).s, addr, addr);
    } else {
        char text[64];
        m6809_text(ins, text, sizeof text);
        sb_printf(o, "%s: STEP(0x%04x); cycles -= %d;  /* %s */\n",
                  label(space, ins->addr).s, addr, cycles_of(ins), text);
    }
    if (space == SP_FIXED)
        for (int i = 0; i < RECOMP_MAX_HOOKS; i++)
            if (g->hooks[i].id && g->hooks[i].addr == addr) {
                sb_printf(o, LINE "if (gng_hook(%d)) ", g->hooks[i].id);
                put_jump(g, SP_FIXED, g->hooks[i].dest);
                sb_puts(o, "\n");
            }

    if (is_wide(m)) {
        put_wide(g, ins);
    } else if (on_ab && mode != M_INH && is_acc8(op)) {
        put_acc8(g, ins, op, reg_name(last));
    } else if (starts(m, "lea")) {
        put_ea(g, ins);
        sb_printf(o, LINE "%s = ea;\n", reg_name(last));
        if (last == 'x' || last == 'y')
            sb_puts(o, LINE "c.cc &= ~CC_Z; if (!ea) c.cc |= CC_Z;\n");
    } else if (mode != M_INH && is_rmw(m)) {
        put_ea(g, ins);
        if (is(m, "tst")) sb_puts(o, LINE "op_tst(RD8(ea));\n");
        else if (is(m, "clr")) sb_puts(o, LINE "WR8(ea, op_clr(0));\n");
        else sb_printf(o, LINE "WR8(ea, op_%s(RD8(ea)));\n", m);
    } else if (mode == M_INH && on_ab && is_rmw(op)) {
        const char *r = reg_name(last);
        if (is(op, "tst")) sb_printf(o, LINE "op_tst(%s);\n", r);
        else sb_printf(o, LINE "%s = op_%s(%s);\n", r, op, r);
    } else if (is(m, "jmp")) {
        if (mode == M_EXT || (mode == M_IDX && ins->idx.kind == IX_PCR && !ins->idx.indirect)) {
            sb_puts(o, LINE);
            put_jump(g, space, mode == M_EXT ? ins->value : ((int)nxt + ins->idx.offset) & 0xFFFF);
            sb_puts(o, "\n");
        } else {
            put_ea(g, ins);
            sb_puts(o, LINE "c.pc = ea; goto dispatch;\n");
        }
        flow_end = 1;
    } else if (is(m, "jsr")) {
        put_ea(g, ins);
        sb_printf(o, LINE "push16(&c.s, 0x%04x);\n" LINE, nxt);
        if (mode == M_EXT) put_jump(g, space, ins->value);
        else sb_puts(o, "c.pc = ea; goto dispatch;");
        sb_puts(o, "\n");
        flow_end = 1;
    } else if (is(m, "bsr") || is(m, "lbsr")) {
        sb_printf(o, LINE "push16(&c.s, 0x%04x);\n" LINE, nxt);
        put_jump(g, space, ins->target);
        sb_puts(o, "\n");
        flow_end = 1;
    } else if (mode == M_REL8 || mode == M_REL16) {
        const char *cond = branch_cond(m);
        if (is(cond, "1")) {
            sb_puts(o, LINE);
            put_jump(g, space, ins->target);
            sb_puts(o, "\n");
            flow_end = 1;
        } else if (!is(cond, "0")) {
            sb_printf(o, LINE "if (%s) %s", cond, mode == M_REL16 ? "{ cycles -= 1; " : "");
            put_jump(g, space, ins->target);
            sb_puts(o, mode == M_REL16 ? " }\n" : "\n");
        }
    } else if (mode == M_PSH) {
        const char *sp = last == 's' ? "s" : "u", *other = last == 's' ? "u" : "s";
        if (starts(m, "psh")) {
            sb_printf(o, LINE "op_psh(&c.%s, c.%s, 0x%02x, 0x%04x);\n", sp, other, val, nxt);
        } else {
            sb_printf(o, LINE "op_pul(&c.%s, &c.%s, 0x%02x);\n", sp, other, val);
            if (val & 0x80) {           /* pulled the PC */
                sb_puts(o, LINE "goto dispatch;\n");
                flow_end = 1;
            }
        }
    } else if (is(m, "rts")) {
        sb_puts(o, LINE "c.pc = pull16(&c.s); goto dispatch;\n");
        flow_end = 1;
    } else if (is(m, "rti")) {
        sb_puts(o, LINE "op_rti(); goto dispatch;\n");
        flow_end = 1;
    } else if (is(m, "tfr") || is(m, "exg")) {
        if (is(m, "tfr")) sb_printf(o, LINE "op_tfr(0x%02x);\n", val);
        else sb_printf(o, LINE "c.pc = 0x%04x; op_exg(0x%02x);\n", nxt, val);
        if (is(ins->regs[1], "pc") || (is(m, "exg") && is(ins->regs[0], "pc"))) {
            sb_puts(o, LINE "goto dispatch;\n");
            flow_end = 1;
        }
    } else if (is(m, "orcc")) {
        sb_printf(o, LINE "c.cc |= 0x%02x;\n", val);
    } else if (is(m, "andcc")) {
        sb_printf(o, LINE "c.cc &= 0x%02x;\n", val);
    } else if (is(m, "abx")) {
        sb_puts(o, LINE "c.x = (uint16_t)(c.x + c.b);\n");
    } else if (is(m, "mul") || is(m, "sex") || is(m, "daa")) {
        sb_printf(o, LINE "op_%s();\n", m);
    } else if (is(m, "nop")) {
        /* nothing to do */
    } else if (is(m, "sync")) {
        /* wait for an interrupt, even a masked one */
        sb_printf(o, LINE "if (!irq_line) { c.pc = 0x%04x; cycles = 0; cpu_stop = 1; return; }\n", addr);
    } else {                            /* cwai, swi, swi2, swi3: the game never uses them */
        sb_printf(o, LINE "fatal(\"instrucción no soportada (%s)\", 0x%04x);\n", m, addr);
        flow_end = 1;
        g->st.unsupported++;
    }

    if (!flow_end) {
        const int banked = space < NBANKS;
        const int fall = space == SP_RAM || (banked && nxt >= 0x4000 && nxt < 0x6000) ? space : SP_FIXED;
        /* After bank code writes the bank register, what follows may already
           be another bank: go through dispatch */
        const int writes_bank = mode == M_EXT && ins->value == BANK_REG && starts(m, "st");
        if (writes_bank && banked)
            sb_printf(o, LINE "c.pc = 0x%04x; goto dispatch;\n", nxt);
        else if (!next || next->space != fall || (unsigned)next->ins.addr != nxt) {
            if (in_chunk(g, fall, (int)nxt)) sb_printf(o, LINE "goto %s;\n", label(fall, (int)nxt).s);
            else sb_printf(o, LINE "c.pc = 0x%04x; goto dispatch;\n", nxt);
        }
    }
    g->st.instructions++;
}

static void put_chunk(gen_t *g, const entry_t *first, int n) {
    strbuf_t *o = &g->out;
    sb_puts(o, "/* GENERATED from the ROM. Do not edit it or commit it to git. */\n"
               "#include \"cpu.h\"\n#include \"runtime.h\"\n\n"
               "#define STEP(addr) do { \\\n"
               "    if (cycles <= 0) { c.pc = (addr); cpu_stop = 1; return; } \\\n"
               "    if (irq_line && !(c.cc & CC_I)) { c.pc = (addr); take_irq(); goto dispatch; } \\\n"
               "    dbg_pc = (addr); } while (0)\n\n");
    sb_printf(o, "void %s_chunk_%02d(void) {\n", g->prefix, g->chunk);
    sb_puts(o, "    static void *tab_fixed[0x10000], *tab_bank[5][0x2000], *tab_ram[0x3000];\n"
               "    static int init = 0;\n    uint16_t ea;\n"
               "    (void)ea; (void)tab_fixed; (void)tab_bank; (void)tab_ram;\n"
               "    if (!init) {\n        init = 1;\n");
    for (int i = 0; i < n; i++) {
        const int space = first[i].space, addr = first[i].ins.addr;
        const label_t l = label(space, addr);
        if (space == SP_FIXED) sb_printf(o, "        tab_fixed[0x%04x] = &&%s;\n", (unsigned)addr, l.s);
        else if (space == SP_RAM) sb_printf(o, "        tab_ram[0x%04x] = &&%s;\n", (unsigned)addr, l.s);
        else sb_printf(o, "        tab_bank[%d][0x%04x] = &&%s;\n", space, (unsigned)addr - 0x4000, l.s);
    }
    sb_puts(o, "    }\n"
               "dispatch:\n    {\n        void *t;\n"
               "        if (c.pc >= 0x6000) t = tab_fixed[c.pc];\n"
               "        else if (c.pc >= 0x4000) t = tab_bank[current_bank()][c.pc - 0x4000];\n"
               "        else if (c.pc < 0x3000) t = tab_ram[c.pc];\n"
               "        else t = 0;\n"
               "        if (!t) return;      /* the address belongs to another chunk */\n"
               "        goto *t;\n    }\n");
    for (int i = 0; i < n; i++) put_ins(g, &first[i], i + 1 < n ? &first[i + 1] : NULL);
    sb_puts(o, "}\n");
}

static void put_bytes(strbuf_t *o, const uint8_t *p, int n) {
    sb_puts(o, "{");
    for (int i = 0; i < n; i++) sb_printf(o, i ? ",%d" : "%d", p[i]);
    sb_puts(o, "}");
}

/* Trampoline that goes from chunk to chunk, and which chunk has each address */
static void put_dispatch(gen_t *g) {
    strbuf_t *o = &g->out;
    sb_puts(o, "/* GENERATED from the ROM. Do not edit it or commit it to git. */\n"
               "#include \"cpu.h\"\n#include \"runtime.h\"\n\n");
    for (int n = 0; n < RECOMP_CHUNKS; n++) sb_printf(o, "void %s_chunk_%02d(void);\n", g->prefix, n);
    sb_puts(o, "static void (*const chunks[])(void) = {");
    for (int n = 0; n < RECOMP_CHUNKS; n++) sb_printf(o, "%s%s_chunk_%02d", n ? ", " : "", g->prefix, n);
    sb_puts(o, "};\n\nstatic const uint8_t own_fixed[65536] = ");
    put_bytes(o, g->owner[SP_FIXED], 0x10000);
    sb_puts(o, ";\nstatic const uint8_t own_bank[5][0x2000] = {\n");
    for (int b = 0; b < NBANKS; b++) {
        put_bytes(o, g->owner[b] + 0x4000, 0x2000);
        sb_puts(o, ",\n");
    }
    sb_puts(o, "};\nstatic const uint8_t own_ram[12288] = ");
    put_bytes(o, g->owner[SP_RAM], 0x3000);
    sb_printf(o, ";\n\nvoid %s_cpu_run(int32_t budget) {\n", g->prefix);
    sb_puts(o, "    cycles += budget;\n"
               "    cpu_stop = 0;\n"
               "    while (!cpu_stop) {\n"
               "        uint8_t n;\n"
               "        if (c.pc >= 0x6000) n = own_fixed[c.pc];\n"
               "        else if (c.pc >= 0x4000) n = own_bank[current_bank()][c.pc - 0x4000];\n"
               "        else if (c.pc < 0x3000) n = own_ram[c.pc];\n"
               "        else n = 255;\n"
               "        if (n == 255) fatal(\"salto a código no recompilado\", c.pc);\n"
               "        chunks[n]();\n"
               "    }\n"
               "}\n");
}

static int flush(gen_t *g, const char *outdir, const char *name) {
    strbuf_t path = {0};
    sb_printf(&path, "%s/%s_%s.c", outdir, g->prefix, name);
    int r = g->out.failed || path.failed ? -1 : write_if_changed(path.p, g->out.p, g->out.len);
    sb_free(&path);
    sb_clear(&g->out);
    return r < 0 ? -1 : 0;
}

int recomp_generate(const uint8_t *rom, const char *outdir, const char *prefix, int ram_code,
                    const recomp_hook_t hooks[RECOMP_MAX_HOOKS], recomp_stats_t *stats) {
    int r = -1;
    gen_t *g = calloc(1, sizeof *g);
    if (!g) return -1;
    g->rom = rom;
    g->prefix = prefix;
    g->hooks = hooks;
    /* one spare entry: the decoder writes there before knowing if it is valid */
    g->code = malloc((MAX_INS + 1) * sizeof *g->code);
    if (!g->code) goto end;
    collect(g, ram_code);

    /* 16 medium-sized functions compile much faster than a huge one. Each one
       jumps with 'goto' inside itself and returns to the trampoline otherwise */
    const int per = (g->n + RECOMP_CHUNKS - 1) / RECOMP_CHUNKS;
    memset(g->owner, NO_CHUNK, sizeof g->owner);
    for (int i = 0; i < g->n; i++)
        g->owner[g->code[i].space][g->code[i].ins.addr] = (uint8_t)(i / per);
    for (g->chunk = 0; g->chunk < RECOMP_CHUNKS; g->chunk++) {
        int from = g->chunk * per, n = g->n - from;
        if (n > per) n = per;
        put_chunk(g, g->code + from, n > 0 ? n : 0);
        char name[16];
        snprintf(name, sizeof name, "code_%02d", g->chunk);
        if (flush(g, outdir, name)) goto end;
    }
    put_dispatch(g);
    if (flush(g, outdir, "dispatch")) goto end;
    if (stats) *stats = g->st;
    r = 0;
end:
    sb_free(&g->out);
    free(g->code);
    free(g);
    return r;
}
