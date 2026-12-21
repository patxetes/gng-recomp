#ifndef GNG_M6809_H
#define GNG_M6809_H

#include <stddef.h>
#include <stdint.h>

/* Addressing modes */
typedef enum {
    M_NONE, M_INH, M_IMM8, M_IMM16, M_DIR, M_IDX, M_EXT, M_REL8, M_REL16, M_REGS, M_PSH
} m6809_mode_t;

/* Kinds of indexed operand */
typedef enum {
    IX_OFF, IX_INC1, IX_INC2, IX_DEC1, IX_DEC2, IX_ACC, IX_PCR, IX_EXT
} m6809_idx_kind_t;

typedef struct {
    m6809_idx_kind_t kind;
    char reg;           /* 'x', 'y', 'u', 's' (IX_PCR and IX_EXT do not use it) */
    char acc;           /* 'a', 'b' or 'd' for IX_ACC */
    int offset;         /* signed offset, or the address for IX_EXT */
    int indirect;
    int size;           /* bytes it takes: postbyte + extension */
    int short5;         /* 5-bit offset inside the postbyte (costs 1 extra cycle) */
} m6809_idx_t;

typedef struct {
    int addr;
    int size;
    char mnem[6];
    m6809_mode_t mode;
    int opcode;         /* with its page: 0xxx, 0x10xx or 0x11xx */
    int value;          /* immediate, address (direct/extended) or postbyte */
    int target;         /* destination of relative branches */
    m6809_idx_t idx;
    int nregs;
    const char *regs[8];    /* TFR/EXG: source, destination; PSH/PUL: in stacking order */
} m6809_ins_t;

/* Reads one byte; addresses may go past 0xffff, it is up to the callback to wrap them */
typedef uint8_t (*m6809_read_t)(void *ctx, int addr);

/* Decode the instruction at 'addr'. Returns 1, or 0 if there is no valid instruction. */
int m6809_decode(m6809_read_t read, void *ctx, int addr, m6809_ins_t *out);

/* Assembly text of an instruction ("lda   #$05") */
void m6809_text(const m6809_ins_t *ins, char *buf, size_t n);

#endif
