#include "internal.h"

#include "rv/bits.h"

#define RD_I  BITS(inst, 11, 7)
#define RS1_I BITS(inst, 19, 15)
#define RS2_I BITS(inst, 24, 20)
#define F3    BITS(inst, 14, 12)
#define F5    BITS(inst, 31, 27)
#define F7    BITS(inst, 31, 25)

#define IMM_I SEXT(BITS(inst, 31, 20), 12)
#define IMM_S SEXT((BITS(inst, 31, 25) << 5) | BITS(inst, 11, 7), 12)
#define IMM_B SEXT((BITS(inst, 31, 31) << 12) | (BITS(inst, 7, 7) << 11) |   \
                       (BITS(inst, 30, 25) << 5) | (BITS(inst, 11, 8) << 1), \
                   13)
#define IMM_U SEXT(BITS(inst, 31, 12) << 12, 32)
#define IMM_J SEXT((BITS(inst, 31, 31) << 20) | (BITS(inst, 19, 12) << 12) |   \
                       (BITS(inst, 20, 20) << 11) | (BITS(inst, 30, 21) << 1), \
                   21)

static void decode_branch(inst_t *in, u32 inst)
{
    in->imm = (u64)IMM_B;
    switch (F3) {
    MATCH(0x0, in->op = OP_BEQ);
    MATCH(0x1, in->op = OP_BNE);
    MATCH(0x4, in->op = OP_BLT);
    MATCH(0x5, in->op = OP_BGE);
    MATCH(0x6, in->op = OP_BLTU);
    MATCH(0x7, in->op = OP_BGEU);
    DEFAULT(in->op = OP_ILLEGAL);
    }
}

static void decode_load(inst_t *in, u32 inst)
{
    in->imm = (u64)IMM_I;
    switch (F3) {
    MATCH(0x0, in->op = OP_LB);
    MATCH(0x1, in->op = OP_LH);
    MATCH(0x2, in->op = OP_LW);
    MATCH(0x3, in->op = OP_LD);
    MATCH(0x4, in->op = OP_LBU);
    MATCH(0x5, in->op = OP_LHU);
    MATCH(0x6, in->op = OP_LWU);
    DEFAULT(in->op = OP_ILLEGAL);
    }
}

static void decode_store(inst_t *in, u32 inst)
{
    in->imm = (u64)IMM_S;
    switch (F3) {
    MATCH(0x0, in->op = OP_SB);
    MATCH(0x1, in->op = OP_SH);
    MATCH(0x2, in->op = OP_SW);
    MATCH(0x3, in->op = OP_SD);
    DEFAULT(in->op = OP_ILLEGAL);
    }
}

static void decode_op_imm(inst_t *in, u32 inst)
{
    in->imm = (u64)IMM_I;
    switch (F3) {
    MATCH(0x0, in->op = OP_ADDI);
    MATCH(0x1,
          in->op = OP_SLLI;
          in->imm &= 0x3f);
    MATCH(0x2, in->op = OP_SLTI);
    MATCH(0x3, in->op = OP_SLTIU);
    MATCH(0x4, in->op = OP_XORI);
    MATCH(0x5,
          in->op = (F7 & 0x20) ? OP_SRAI : OP_SRLI;
          in->imm &= 0x3f);
    MATCH(0x6, in->op = OP_ORI);
    MATCH(0x7, in->op = OP_ANDI);
    DEFAULT(in->op = OP_ILLEGAL);
    }
}

static void decode_op_imm32(inst_t *in, u32 inst)
{
    in->imm = (u64)IMM_I;
    switch (F3) {
    MATCH(0x0, in->op = OP_ADDIW);
    MATCH(0x1,
          in->op = OP_SLLIW;
          in->imm &= 0x1f);
    MATCH(0x5,
          in->op = (F7 & 0x20) ? OP_SRAIW : OP_SRLIW;
          in->imm &= 0x1f);
    DEFAULT(in->op = OP_ILLEGAL);
    }
}

static void decode_op(inst_t *in, u32 inst)
{
    if (F7 == 0x01) {
        in->op  = OP_M;
        in->sub = (u8)F3;
        return;
    }

    switch (F3) {
    MATCH(0x0, in->op = (F7 & 0x20) ? OP_SUB : OP_ADD);
    MATCH(0x1, in->op = OP_SLL);
    MATCH(0x2, in->op = OP_SLT);
    MATCH(0x3, in->op = OP_SLTU);
    MATCH(0x4, in->op = OP_XOR);
    MATCH(0x5, in->op = (F7 & 0x20) ? OP_SRA : OP_SRL);
    MATCH(0x6, in->op = OP_OR);
    MATCH(0x7, in->op = OP_AND);
    DEFAULT(in->op = OP_ILLEGAL);
    }
}

static void decode_op32(inst_t *in, u32 inst)
{
    if (F7 == 0x01) {
        in->op  = OP_MW;
        in->sub = (u8)F3;
        return;
    }

    switch (F3) {
    MATCH(0x0, in->op = (F7 & 0x20) ? OP_SUBW : OP_ADDW);
    MATCH(0x1, in->op = OP_SLLW);
    MATCH(0x5, in->op = (F7 & 0x20) ? OP_SRAW : OP_SRLW);
    DEFAULT(in->op = OP_ILLEGAL);
    }
}

static void decode_amo(inst_t *in, u32 inst)
{
    if (F3 != 0x2 && F3 != 0x3) return;
    in->op  = (F3 == 0x2) ? OP_AMO_W : OP_AMO_D;
    in->sub = (u8)F5;
}

static void decode_fma(inst_t *in, u32 inst)
{
    u64 fmt = BITS(inst, 26, 25);
    if (fmt > 1) return;
    in->sub = (u8)F5; // rs3
    in->imm = F3;     // rm

    switch (BITS(inst, 6, 0)) {
    MATCH(0x43, in->op = fmt ? OP_FMADD_D : OP_FMADD_S);
    MATCH(0x47, in->op = fmt ? OP_FMSUB_D : OP_FMSUB_S);
    MATCH(0x4B, in->op = fmt ? OP_FNMSUB_D : OP_FNMSUB_S);
    MATCH(0x4F, in->op = fmt ? OP_FNMADD_D : OP_FNMADD_S);
    DEFAULT((void)0);
    }
}

static void decode_fp(inst_t *in, u32 inst)
{
    u64 fmt = BITS(inst, 26, 25);
    if (fmt > 1) return;
    in->sub = (u8)F3; // rm / funct3

    switch (F5) {
    MATCH(0x00, in->op = fmt ? OP_FADD_D : OP_FADD_S);
    MATCH(0x01, in->op = fmt ? OP_FSUB_D : OP_FSUB_S);
    MATCH(0x02, in->op = fmt ? OP_FMUL_D : OP_FMUL_S);
    MATCH(0x03, in->op = fmt ? OP_FDIV_D : OP_FDIV_S);
    MATCH(0x04,
          if (F3 <= 2) in->op = fmt ? OP_FSGNJ_D : OP_FSGNJ_S);
    MATCH(0x05,
          if (F3 <= 1) in->op = fmt ? OP_FMINMAX_D : OP_FMINMAX_S);
    MATCH(0x08,
          if (RS2_I == (fmt ? 0 : 1)) {
              in->op  = OP_FCVT_FF;
              in->imm = fmt; // 0: S.D, 1: D.S
          });
    MATCH(0x0B,
          if (RS2_I == 0) in->op = fmt ? OP_FSQRT_D : OP_FSQRT_S);
    MATCH(0x14,
          if (F3 <= 2) in->op = fmt ? OP_FCMP_D : OP_FCMP_S);
    MATCH(0x18,
          if (RS2_I <= 3) {
              in->op  = OP_FCVT_FI;
              in->imm = fmt; // 0: from S, 1: from D
          });
    MATCH(0x1A,
          if (RS2_I <= 3) {
              in->op  = OP_FCVT_IF;
              in->imm = fmt; // 0: to S, 1: to D
          });
    MATCH(0x1C,
          if (RS2_I == 0 && F3 <= 1) {
              in->op  = F3 ? OP_FCLASS : OP_FMV_X_F;
              in->imm = fmt;
          });
    MATCH(0x1E,
          if (RS2_I == 0 && F3 == 0) {
              in->op  = OP_FMV_F_X;
              in->imm = fmt;
          });
    DEFAULT((void)0);
    }
}

static void decode_sys(inst_t *in, u32 inst)
{
    in->sub = (u8)F3;
    if (F3 == 0x0) {
        in->op = OP_SYS;
    } else if (F3 != 0x4) {
        in->op = OP_CSR;
    }
}

inst_t decode_32(u32 inst)
{
    inst_t in = {.imm = inst, .op = OP_ILLEGAL, .rd = (u8)RD_I, .rs1 = (u8)RS1_I, .rs2 = (u8)RS2_I, .len = 4};

    switch (BITS(inst, 6, 0)) {
    MATCH(0x37,
          in.op  = OP_LUI;
          in.imm = (u64)IMM_U);
    MATCH(0x17,
          in.op  = OP_AUIPC;
          in.imm = (u64)IMM_U);
    MATCH(0x6F,
          in.op  = OP_JAL;
          in.imm = (u64)IMM_J);
    MATCH(0x67,
          in.op  = OP_JALR;
          in.imm = (u64)IMM_I);
    MATCH(0x63, decode_branch(&in, inst));
    MATCH(0x03, decode_load(&in, inst));
    MATCH(0x07,
          if (F3 == 2 || F3 == 3) {
              in.op  = (F3 == 2) ? OP_FLW : OP_FLD;
              in.imm = (u64)IMM_I;
          });
    MATCH(0x23, decode_store(&in, inst));
    MATCH(0x43, decode_fma(&in, inst));
    MATCH(0x47, decode_fma(&in, inst));
    MATCH(0x4B, decode_fma(&in, inst));
    MATCH(0x4F, decode_fma(&in, inst));
    MATCH(0x53, decode_fp(&in, inst));
    MATCH(0x27,
          if (F3 == 2 || F3 == 3) {
              in.op  = (F3 == 2) ? OP_FSW : OP_FSD;
              in.imm = (u64)IMM_S;
          });
    MATCH(0x13, decode_op_imm(&in, inst));
    MATCH(0x1B, decode_op_imm32(&in, inst));
    MATCH(0x33, decode_op(&in, inst));
    MATCH(0x3B, decode_op32(&in, inst));
    MATCH(0x2F, decode_amo(&in, inst));
    MATCH(0x73, decode_sys(&in, inst));
    MATCH(0x0F, in.op = (F3 == 1) ? OP_FENCE_I : OP_FENCE);
    DEFAULT((void)0);
    }

    if (in.op == OP_ILLEGAL) in.imm = inst;
    return in;
}
