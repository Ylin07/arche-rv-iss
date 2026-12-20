#include "internal.h"

#include "rv/bits.h"

#define F3       BITS(inst, 15, 13)
#define RD_I     BITS(inst, 11, 7)
#define RS2_I    BITS(inst, 6, 2)
#define RS1P     (8 + BITS(inst, 9, 7))
#define RS2P     (8 + BITS(inst, 4, 2))
#define SHAMT    ((BITS(inst, 12, 12) << 5) | BITS(inst, 6, 2))

#define IMM_CI   SEXT((BITS(inst, 12, 12) << 5) | BITS(inst, 6, 2), 6)
#define IMM_4SPN ((BITS(inst, 10, 7) << 6) | (BITS(inst, 12, 11) << 4) | (BITS(inst, 5, 5) << 3) | (BITS(inst, 6, 6) << 2))
#define IMM_LW   ((BITS(inst, 5, 5) << 6) | (BITS(inst, 12, 10) << 3) | (BITS(inst, 6, 6) << 2))
#define IMM_LD   ((BITS(inst, 6, 5) << 6) | (BITS(inst, 12, 10) << 3))
#define IMM_LWSP ((BITS(inst, 3, 2) << 6) | (BITS(inst, 12, 12) << 5) | (BITS(inst, 6, 4) << 2))
#define IMM_LDSP ((BITS(inst, 4, 2) << 6) | (BITS(inst, 12, 12) << 5) | (BITS(inst, 6, 5) << 3))
#define IMM_SWSP ((BITS(inst, 8, 7) << 6) | (BITS(inst, 12, 9) << 2))
#define IMM_SDSP ((BITS(inst, 9, 7) << 6) | (BITS(inst, 12, 10) << 3))
#define IMM_16SP SEXT((BITS(inst, 12, 12) << 9) | (BITS(inst, 4, 3) << 7) | (BITS(inst, 5, 5) << 6) | \
                          (BITS(inst, 2, 2) << 5) | (BITS(inst, 6, 6) << 4),                          \
                      10)
#define IMM_J SEXT((BITS(inst, 12, 12) << 11) | (BITS(inst, 8, 8) << 10) | (BITS(inst, 10, 9) << 8) | \
                       (BITS(inst, 6, 6) << 7) | (BITS(inst, 7, 7) << 6) | (BITS(inst, 2, 2) << 5) |  \
                       (BITS(inst, 11, 11) << 4) | (BITS(inst, 5, 3) << 1),                           \
                   12)
#define IMM_B SEXT((BITS(inst, 12, 12) << 8) | (BITS(inst, 6, 5) << 6) | (BITS(inst, 2, 2) << 5) | \
                       (BITS(inst, 11, 10) << 3) | (BITS(inst, 4, 3) << 1),                        \
                   9)

static inline inst_t make_c(u8 op, u64 rd, u64 rs1, u64 rs2, u64 imm)
{
    return (inst_t){.imm = imm, .op = op, .rd = (u8)rd, .rs1 = (u8)rs1, .rs2 = (u8)rs2, .len = 2};
}

static inline inst_t make_illegal(u16 inst)
{
    return (inst_t){.imm = inst, .op = OP_ILLEGAL, .len = 2};
}

static inst_t decode_c0(u16 inst)
{
    switch (F3) {
    // C.ADDI4SPN
    MATCH(0, return IMM_4SPN ? make_c(OP_ADDI, RS2P, 2, 0, IMM_4SPN) : make_illegal(inst));
    // C.FLD
    MATCH(1, return make_c(OP_FLD, RS2P, RS1P, 0, IMM_LD));
    // C.LW
    MATCH(2, return make_c(OP_LW, RS2P, RS1P, 0, IMM_LW));
    // C.LD
    MATCH(3, return make_c(OP_LD, RS2P, RS1P, 0, IMM_LD));
    // C.FSD
    MATCH(5, return make_c(OP_FSD, 0, RS1P, RS2P, IMM_LD));
    // C.SW
    MATCH(6, return make_c(OP_SW, 0, RS1P, RS2P, IMM_LW));
    // C.SD
    MATCH(7, return make_c(OP_SD, 0, RS1P, RS2P, IMM_LD));
    DEFAULT(return make_illegal(inst));
    }
}

static inst_t decode_c1_alu(u16 inst)
{
    switch (BITS(inst, 11, 10)) {
    // C.SRLI
    MATCH(0, return make_c(OP_SRLI, RS1P, RS1P, 0, SHAMT));
    // C.SRAI
    MATCH(1, return make_c(OP_SRAI, RS1P, RS1P, 0, SHAMT));
    // C.ANDI
    MATCH(2, return make_c(OP_ANDI, RS1P, RS1P, 0, (u64)IMM_CI));
    DEFAULT(break);
    }

    switch ((BITS(inst, 12, 12) << 2) | BITS(inst, 6, 5)) {
    // C.SUB
    MATCH(0, return make_c(OP_SUB, RS1P, RS1P, RS2P, 0));
    // C.XOR
    MATCH(1, return make_c(OP_XOR, RS1P, RS1P, RS2P, 0));
    // C.OR
    MATCH(2, return make_c(OP_OR, RS1P, RS1P, RS2P, 0));
    // C.AND
    MATCH(3, return make_c(OP_AND, RS1P, RS1P, RS2P, 0));
    // C.SUBW
    MATCH(4, return make_c(OP_SUBW, RS1P, RS1P, RS2P, 0));
    // C.ADDW
    MATCH(5, return make_c(OP_ADDW, RS1P, RS1P, RS2P, 0));
    DEFAULT(return make_illegal(inst));
    }
}

static inst_t decode_c1(u16 inst)
{
    switch (F3) {
    // C.NOP / C.ADDI
    MATCH(0, return make_c(OP_ADDI, RD_I, RD_I, 0, (u64)IMM_CI));
    // C.ADDIW
    MATCH(1, return RD_I ? make_c(OP_ADDIW, RD_I, RD_I, 0, (u64)IMM_CI) : make_illegal(inst));
    // C.LI
    MATCH(2, return make_c(OP_LUI, RD_I, 0, 0, (u64)IMM_CI));
    // C.ADDI16SP / C.LUI
    MATCH(3,
          if (RD_I == 2) return IMM_16SP ? make_c(OP_ADDI, 2, 2, 0, (u64)IMM_16SP) : make_illegal(inst);
          return IMM_CI ? make_c(OP_LUI, RD_I, 0, 0, (u64)IMM_CI << 12) : make_illegal(inst));
    // C.SRLI / C.SRAI / C.ANDI / C.SUB..ADDW
    MATCH(4, return decode_c1_alu(inst));
    // C.J
    MATCH(5, return make_c(OP_JAL, 0, 0, 0, (u64)IMM_J));
    // C.BEQZ
    MATCH(6, return make_c(OP_BEQ, 0, RS1P, 0, (u64)IMM_B));
    // C.BNEZ
    MATCH(7, return make_c(OP_BNE, 0, RS1P, 0, (u64)IMM_B));
    DEFAULT(return make_illegal(inst));
    }
}

static inst_t decode_c2_cr(u16 inst)
{
    if (!BITS(inst, 12, 12)) {
        // C.MV
        if (RS2_I) return make_c(OP_ADD, RD_I, 0, RS2_I, 0);
        // C.JR
        return RD_I ? make_c(OP_JALR, 0, RD_I, 0, 0) : make_illegal(inst);
    }

    // C.EBREAK
    if (RD_I == 0 && RS2_I == 0) return make_c(OP_EBREAK, 0, 0, 0, 0);
    // C.JALR
    if (RS2_I == 0) return make_c(OP_JALR, 1, RD_I, 0, 0);
    // C.ADD
    return make_c(OP_ADD, RD_I, RD_I, RS2_I, 0);
}

static inst_t decode_c2(u16 inst)
{
    switch (F3) {
    // C.SLLI
    MATCH(0, return make_c(OP_SLLI, RD_I, RD_I, 0, SHAMT));
    // C.FLDSP
    MATCH(1, return make_c(OP_FLD, RD_I, 2, 0, IMM_LDSP));
    // C.LWSP
    MATCH(2, return RD_I ? make_c(OP_LW, RD_I, 2, 0, IMM_LWSP) : make_illegal(inst));
    // C.LDSP
    MATCH(3, return RD_I ? make_c(OP_LD, RD_I, 2, 0, IMM_LDSP) : make_illegal(inst));
    // C.JR / C.MV / C.EBREAK / C.JALR / C.ADD
    MATCH(4, return decode_c2_cr(inst));
    // C.FSDSP
    MATCH(5, return make_c(OP_FSD, 0, 2, RS2_I, IMM_SDSP));
    // C.SWSP
    MATCH(6, return make_c(OP_SW, 0, 2, RS2_I, IMM_SWSP));
    // C.SDSP
    MATCH(7, return make_c(OP_SD, 0, 2, RS2_I, IMM_SDSP));
    DEFAULT(return make_illegal(inst));
    }
}

inst_t decode_16(u16 inst)
{
    switch (inst & 0x3u) {
    MATCH(0, return decode_c0(inst));
    MATCH(1, return decode_c1(inst));
    MATCH(2, return decode_c2(inst));
    DEFAULT(return make_illegal(inst));
    }
}
