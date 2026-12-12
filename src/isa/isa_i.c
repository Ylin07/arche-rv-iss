#include "internal.h"

#include "rv/mmu.h"
#include "rv/trap.h"

u64 exec_branch(cpu_t *cpu, u32 inst, u64 next_pc)
{
    bool take = false;
    switch (F3) {
    // BEQ
    MATCH(0x0, take = (RS1 == RS2));
    // BNE
    MATCH(0x1, take = (RS1 != RS2));
    // BLT
    MATCH(0x4, take = ((i64)RS1 < (i64)RS2));
    // BGE
    MATCH(0x5, take = ((i64)RS1 >= (i64)RS2));
    // BLTU
    MATCH(0x6, take = ((u64)RS1 < (u64)RS2));
    // BGEU
    MATCH(0x7, take = ((u64)RS1 >= (u64)RS2));
    DEFAULT((void)0);
    }
    if (!take) return next_pc;

    u64 target = cpu->pc + IMM_B;
    if (target & 3) {
        trap_raise(cpu, EXC_INST_ADDR_MISALIGNED, target);
        return cpu->pc;
    }
    return target;
}

void exec_load(cpu_t *cpu, u32 inst)
{
    u64 val = 0;

    switch (F3) {
    // LB
    MATCH(0x0, val = (i8)mmu_load(cpu, VA_I, 1));
    // LH
    MATCH(0x1, val = (i16)mmu_load(cpu, VA_I, 2));
    // LW
    MATCH(0x2, val = (i32)mmu_load(cpu, VA_I, 4));
    // LD
    MATCH(0x3, val = mmu_load(cpu, VA_I, 8));
    // LBU
    MATCH(0x4, val = mmu_load(cpu, VA_I, 1));
    // LHU
    MATCH(0x5, val = mmu_load(cpu, VA_I, 2));
    // LWU
    MATCH(0x6, val = mmu_load(cpu, VA_I, 4));
    DEFAULT(return);
    }

    if (!cpu->trapped) SET_RD(val);
}

void exec_store(cpu_t *cpu, u32 inst)
{
    cpu->res_valid = false;
    switch (F3) {
    // SB
    MATCH(0x0, mmu_store(cpu, VA_S, 1, RS2));
    // SH
    MATCH(0x1, mmu_store(cpu, VA_S, 2, RS2));
    // SW
    MATCH(0x2, mmu_store(cpu, VA_S, 4, RS2));
    // SD
    MATCH(0x3, mmu_store(cpu, VA_S, 8, RS2));
    DEFAULT((void)0);
    }
}

void exec_op_imm(cpu_t *cpu, u32 inst)
{
    switch (F3) {
    // ADDI
    MATCH(0x0, SET_RD(RS1 + IMM_I));
    // SLLI
    MATCH(0x1, SET_RD(RS1 << (IMM_I & 0x3f)));
    // SLTI
    MATCH(0x2, SET_RD((i64)RS1 < IMM_I));
    // SLTIU
    MATCH(0x3, SET_RD((u64)RS1 < (u64)IMM_I));
    // XORI
    MATCH(0x4, SET_RD(RS1 ^ IMM_I));
    // SRLI / SRAI
    MATCH(0x5, SET_RD((F7 & 0x20) ? (u64)((i64)RS1 >> (IMM_I & 0x3f)) : ((u64)RS1 >> (IMM_I & 0x3f))));
    // ORI
    MATCH(0x6, SET_RD(RS1 | IMM_I));
    // ANDI
    MATCH(0x7, SET_RD(RS1 & IMM_I));
    DEFAULT((void)0);
    }
}

void exec_op_imm32(cpu_t *cpu, u32 inst)
{
    switch (F3) {
    // ADDIW
    MATCH(0x0, SET_RD((i32)(RS1 + IMM_I)));
    // SLLIW
    MATCH(0x1, SET_RD((i32)((u32)RS1 << (IMM_I & 0x1f))));
    // SRLIW / SRAW
    MATCH(0x5, SET_RD((F7 & 0x20) ? ((i32)RS1 >> (IMM_I & 0x1f)) : ((i32)((u32)RS1 >> (IMM_I & 0x1f)))));
    DEFAULT((void)0);
    }
}

void exec_op_i(cpu_t *cpu, u32 inst)
{
    switch (F3) {
    // ADD / SUB
    MATCH(0x0, SET_RD((F7 & 0x20) ? (RS1 - RS2) : (RS1 + RS2)));
    // SLL
    MATCH(0x1, SET_RD(RS1 << (RS2 & 0x3f)));
    // SLT
    MATCH(0x2, SET_RD((i64)RS1 < (i64)RS2));
    // SLTU
    MATCH(0x3, SET_RD((u64)RS1 < (u64)RS2));
    // XOR
    MATCH(0x4, SET_RD(RS1 ^ RS2));
    // SRL / SRA
    MATCH(0x5, SET_RD((F7 & 0x20) ? (u64)((i64)RS1 >> (RS2 & 0x3f)) : ((u64)RS1 >> (RS2 & 0x3f))));
    // OR
    MATCH(0x6, SET_RD(RS1 | RS2));
    // AND
    MATCH(0x7, SET_RD(RS1 & RS2));
    DEFAULT((void)0);
    }
}

void exec_op_i32(cpu_t *cpu, u32 inst)
{
    switch (F3) {
    // ADDW / SUBW
    MATCH(0x0, SET_RD((F7 & 0x20) ? (i32)(RS1 - RS2) : (i32)(RS1 + RS2)));
    // SLLW
    MATCH(0x1, SET_RD((i32)((u32)RS1 << (RS2 & 0x1f))));
    // SRLW / SRAW
    MATCH(0x5, SET_RD((F7 & 0x20) ? ((i32)RS1 >> (RS2 & 0x1f)) : ((i32)((u32)RS1 >> (RS2 & 0x1f)))));
    DEFAULT((void)0);
    }
}
