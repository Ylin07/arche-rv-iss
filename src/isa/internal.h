#pragma once

#include "rv/cpu.h"
#include "rv/types.h"

#define RS1       (cpu->regs[in->rs1])
#define RS2       (cpu->regs[in->rs2])
#define IMM       (in->imm)
#define SET_RD(v) cpu_set_reg(cpu, in->rd, (v))

#define MATCH(pattern, expr) \
    case (pattern): expr; break
#define DEFAULT(expr) \
    default: expr; break

// clang-format off
typedef enum {
    OP_ILLEGAL = 0, OP_FENCE, OP_FENCE_I, OP_EBREAK, OP_SYS, OP_CSR, OP_AMO_W, OP_AMO_D, OP_M, OP_MW,
    OP_LUI, OP_AUIPC, OP_JAL, OP_JALR,
    OP_BEQ, OP_BNE, OP_BLT, OP_BGE, OP_BLTU, OP_BGEU,
    OP_LB, OP_LH, OP_LW, OP_LD, OP_LBU, OP_LHU, OP_LWU,
    OP_SB, OP_SH, OP_SW, OP_SD,
    OP_FLW, OP_FLD, OP_FSW, OP_FSD,
    OP_FMADD_S, OP_FMSUB_S, OP_FNMSUB_S, OP_FNMADD_S,
    OP_FMADD_D, OP_FMSUB_D, OP_FNMSUB_D, OP_FNMADD_D,
    OP_FADD_S, OP_FSUB_S, OP_FMUL_S, OP_FDIV_S, OP_FSQRT_S,
    OP_FADD_D, OP_FSUB_D, OP_FMUL_D, OP_FDIV_D, OP_FSQRT_D,
    OP_FSGNJ_S, OP_FSGNJ_D, OP_FMINMAX_S, OP_FMINMAX_D, OP_FCMP_S, OP_FCMP_D,
    OP_FMV_X_F, OP_FMV_F_X, OP_FCLASS, OP_FCVT_FF, OP_FCVT_FI, OP_FCVT_IF,
    OP_ADDI, OP_SLLI, OP_SLTI, OP_SLTIU, OP_XORI, OP_SRLI, OP_SRAI, OP_ORI, OP_ANDI,
    OP_ADDIW, OP_SLLIW, OP_SRLIW, OP_SRAIW,
    OP_ADD, OP_SUB, OP_SLL, OP_SLT, OP_SLTU, OP_XOR, OP_SRL, OP_SRA, OP_OR, OP_AND,
    OP_ADDW, OP_SUBW, OP_SLLW, OP_SRLW, OP_SRAW,
} op_t;
// clang-format on

typedef struct {
    u64 imm;
    u8  op;
    u8  rd;
    u8  rs1;
    u8  rs2;
    u8  sub;
    u8  len;
} inst_t;

// clang-format off
inst_t decode_32(u32 inst);
inst_t decode_16(u16 inst);
u64    exec_inst(cpu_t *cpu, const inst_t *in);
void   exec_m   (cpu_t *cpu, const inst_t *in);
void   exec_a   (cpu_t *cpu, const inst_t *in);
void   exec_f   (cpu_t *cpu, const inst_t *in);
u64    exec_sys (cpu_t *cpu, const inst_t *in, u64 next_pc);
// clang-format on
