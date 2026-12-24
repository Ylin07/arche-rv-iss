#include "internal.h"

#include "rv/isa.h"
#include "rv/mmu.h"
#include "rv/trap.h"

static inline void do_load(cpu_t *cpu, u8 rd, u64 va, u8 len, bool sext)
{
    u64 v = mmu_load(cpu, va, len);
    if (cpu->trapped) return;
    if (sext) {
        if (len == 1) v = (u64)(i64)(i8)v;
        if (len == 2) v = (u64)(i64)(i16)v;
        if (len == 4) v = (u64)(i64)(i32)v;
    }
    cpu_set_reg(cpu, rd, v);
}

static inline void do_store(cpu_t *cpu, u64 va, u8 len, u64 val)
{
    cpu->res_valid = false;
    mmu_store(cpu, va, len, val);
}

static inline u64 do_jmp(cpu_t *cpu, u8 rd, u64 target, u64 next_pc)
{
    cpu_set_reg(cpu, rd, next_pc);
    return target;
}

#ifdef NDEBUG
#define HOT_INLINE __attribute__((always_inline)) inline
#else
#define HOT_INLINE
#endif

HOT_INLINE u64 exec_inst(cpu_t *cpu, const inst_t *in)
{
    u64 next_pc = cpu->pc + in->len;

    if (in->op >= OP_FLW && in->op <= OP_FCVT_IF) {
        exec_f(cpu, in);
        return cpu->trapped ? cpu->pc : next_pc;
    }

    switch (in->op) {
    // UPPER / JUMP
    MATCH(OP_LUI, SET_RD(IMM));
    MATCH(OP_AUIPC, SET_RD(cpu->pc + IMM));
    MATCH(OP_JAL, return do_jmp(cpu, in->rd, cpu->pc + IMM, next_pc));
    MATCH(OP_JALR, return do_jmp(cpu, in->rd, (RS1 + IMM) & ~1ULL, next_pc));

    // BRANCH
    MATCH(OP_BEQ, return (RS1 == RS2) ? cpu->pc + IMM : next_pc);
    MATCH(OP_BNE, return (RS1 != RS2) ? cpu->pc + IMM : next_pc);
    MATCH(OP_BLT, return ((i64)RS1 < (i64)RS2) ? cpu->pc + IMM : next_pc);
    MATCH(OP_BGE, return ((i64)RS1 >= (i64)RS2) ? cpu->pc + IMM : next_pc);
    MATCH(OP_BLTU, return (RS1 < RS2) ? cpu->pc + IMM : next_pc);
    MATCH(OP_BGEU, return (RS1 >= RS2) ? cpu->pc + IMM : next_pc);

    // LOAD / STORE
    MATCH(OP_LB, do_load(cpu, in->rd, RS1 + IMM, 1, true));
    MATCH(OP_LH, do_load(cpu, in->rd, RS1 + IMM, 2, true));
    MATCH(OP_LW, do_load(cpu, in->rd, RS1 + IMM, 4, true));
    MATCH(OP_LD, do_load(cpu, in->rd, RS1 + IMM, 8, false));
    MATCH(OP_LBU, do_load(cpu, in->rd, RS1 + IMM, 1, false));
    MATCH(OP_LHU, do_load(cpu, in->rd, RS1 + IMM, 2, false));
    MATCH(OP_LWU, do_load(cpu, in->rd, RS1 + IMM, 4, false));
    MATCH(OP_SB, do_store(cpu, RS1 + IMM, 1, RS2));
    MATCH(OP_SH, do_store(cpu, RS1 + IMM, 2, RS2));
    MATCH(OP_SW, do_store(cpu, RS1 + IMM, 4, RS2));
    MATCH(OP_SD, do_store(cpu, RS1 + IMM, 8, RS2));

    // OP-IMM / OP-IMM-32
    MATCH(OP_ADDI, SET_RD(RS1 + IMM));
    MATCH(OP_SLLI, SET_RD(RS1 << IMM));
    MATCH(OP_SLTI, SET_RD((i64)RS1 < (i64)IMM));
    MATCH(OP_SLTIU, SET_RD(RS1 < IMM));
    MATCH(OP_XORI, SET_RD(RS1 ^ IMM));
    MATCH(OP_SRLI, SET_RD(RS1 >> IMM));
    MATCH(OP_SRAI, SET_RD((u64)((i64)RS1 >> IMM)));
    MATCH(OP_ORI, SET_RD(RS1 | IMM));
    MATCH(OP_ANDI, SET_RD(RS1 & IMM));
    MATCH(OP_ADDIW, SET_RD((u64)(i64)(i32)(RS1 + IMM)));
    MATCH(OP_SLLIW, SET_RD((u64)(i64)(i32)((u32)RS1 << IMM)));
    MATCH(OP_SRLIW, SET_RD((u64)(i64)(i32)((u32)RS1 >> IMM)));
    MATCH(OP_SRAIW, SET_RD((u64)(i64)((i32)RS1 >> IMM)));

    // OP / OP-32
    MATCH(OP_ADD, SET_RD(RS1 + RS2));
    MATCH(OP_SUB, SET_RD(RS1 - RS2));
    MATCH(OP_SLL, SET_RD(RS1 << (RS2 & 0x3f)));
    MATCH(OP_SLT, SET_RD((i64)RS1 < (i64)RS2));
    MATCH(OP_SLTU, SET_RD(RS1 < RS2));
    MATCH(OP_XOR, SET_RD(RS1 ^ RS2));
    MATCH(OP_SRL, SET_RD(RS1 >> (RS2 & 0x3f)));
    MATCH(OP_SRA, SET_RD((u64)((i64)RS1 >> (RS2 & 0x3f))));
    MATCH(OP_OR, SET_RD(RS1 | RS2));
    MATCH(OP_AND, SET_RD(RS1 & RS2));
    MATCH(OP_ADDW, SET_RD((u64)(i64)(i32)(RS1 + RS2)));
    MATCH(OP_SUBW, SET_RD((u64)(i64)(i32)(RS1 - RS2)));
    MATCH(OP_SLLW, SET_RD((u64)(i64)(i32)((u32)RS1 << (RS2 & 0x1f))));
    MATCH(OP_SRLW, SET_RD((u64)(i64)(i32)((u32)RS1 >> (RS2 & 0x1f))));
    MATCH(OP_SRAW, SET_RD((u64)(i64)((i32)RS1 >> (RS2 & 0x1f))));

    // EXTENSIONS / SYSTEM / TRAP
    MATCH(OP_M, exec_m(cpu, in));
    MATCH(OP_MW, exec_m(cpu, in));
    MATCH(OP_AMO_W, exec_a(cpu, in));
    MATCH(OP_AMO_D, exec_a(cpu, in));
    MATCH(OP_SYS, next_pc = exec_sys(cpu, in, next_pc));
    MATCH(OP_CSR, next_pc = exec_sys(cpu, in, next_pc));
    MATCH(OP_FENCE, (void)0);
    MATCH(OP_FENCE_I, isa_block_flush());
    MATCH(OP_EBREAK, trap_raise(cpu, EXC_BREAKPOINT, 0));
    DEFAULT(trap_raise(cpu, EXC_ILLEGAL_INST, (u32)IMM));
    }

    return cpu->trapped ? cpu->pc : next_pc;
}
