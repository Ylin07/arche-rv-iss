#include "internal.h"

#include "rv/mmu.h"
#include "rv/trap.h"

#define RVC_F3        BITS(inst, 15, 13)
#define RVC_RD        BITS(inst, 11, 7)
#define RVC_RS2       BITS(inst, 6, 2)
#define RVC_RS1P      (8 + BITS(inst, 9, 7))
#define RVC_RS2P      (8 + BITS(inst, 4, 2))
#define RVC_SHAMT     ((BITS(inst, 12, 12) << 5) | BITS(inst, 6, 2))

#define RVC_REG(r)    cpu_get_reg(cpu, (unsigned)(r))
#define RVC_SET(r, v) cpu_set_reg(cpu, (unsigned)(r), (v))
#define RVC_SP        cpu_get_reg(cpu, 2)

#define RVC_IMM_CI    SEXT((BITS(inst, 12, 12) << 5) | BITS(inst, 6, 2), 6)
#define RVC_IMM_4SPN  ((BITS(inst, 10, 7) << 6) | (BITS(inst, 12, 11) << 4) | (BITS(inst, 5, 5) << 3) | (BITS(inst, 6, 6) << 2))
#define RVC_IMM_LW    ((BITS(inst, 5, 5) << 6) | (BITS(inst, 12, 10) << 3) | (BITS(inst, 6, 6) << 2))
#define RVC_IMM_LD    ((BITS(inst, 6, 5) << 6) | (BITS(inst, 12, 10) << 3))
#define RVC_IMM_LWSP  ((BITS(inst, 3, 2) << 6) | (BITS(inst, 12, 12) << 5) | (BITS(inst, 6, 4) << 2))
#define RVC_IMM_LDSP  ((BITS(inst, 4, 2) << 6) | (BITS(inst, 12, 12) << 5) | (BITS(inst, 6, 5) << 3))
#define RVC_IMM_SWSP  ((BITS(inst, 8, 7) << 6) | (BITS(inst, 12, 9) << 2))
#define RVC_IMM_SDSP  ((BITS(inst, 9, 7) << 6) | (BITS(inst, 12, 10) << 3))
#define RVC_IMM_16SP  SEXT((BITS(inst, 12, 12) << 9) | (BITS(inst, 4, 3) << 7) | (BITS(inst, 5, 5) << 6) | \
                              (BITS(inst, 2, 2) << 5) | (BITS(inst, 6, 6) << 4),                           \
                          10)
#define RVC_IMM_J SEXT((BITS(inst, 12, 12) << 11) | (BITS(inst, 8, 8) << 10) | (BITS(inst, 10, 9) << 8) | \
                           (BITS(inst, 6, 6) << 7) | (BITS(inst, 7, 7) << 6) | (BITS(inst, 2, 2) << 5) |  \
                           (BITS(inst, 11, 11) << 4) | (BITS(inst, 5, 3) << 1),                           \
                       12)
#define RVC_IMM_B SEXT((BITS(inst, 12, 12) << 8) | (BITS(inst, 6, 5) << 6) | (BITS(inst, 2, 2) << 5) | \
                           (BITS(inst, 11, 10) << 3) | (BITS(inst, 4, 3) << 1),                        \
                       9)

static void c_load(cpu_t *cpu, u64 rd, u64 va, u8 len)
{
    u64 val = mmu_load(cpu, va, len);
    if (!cpu->trapped) RVC_SET(rd, len == 4 ? (u64)(i64)(i32)val : val);
}

static void c_store(cpu_t *cpu, u64 va, u8 len, u64 val)
{
    cpu->res_valid = false;
    mmu_store(cpu, va, len, val);
}

static void exec_c0(cpu_t *cpu, u16 inst)
{
    switch (RVC_F3) {
    // C.ADDI4SPN
    MATCH(0,
          if (!RVC_IMM_4SPN)
              trap_raise(cpu, EXC_ILLEGAL_INST, inst);
          else
              RVC_SET(RVC_RS2P, RVC_SP + RVC_IMM_4SPN));
    // C.LW
    MATCH(2, c_load(cpu, RVC_RS2P, RVC_REG(RVC_RS1P) + RVC_IMM_LW, 4));
    // C.LD
    MATCH(3, c_load(cpu, RVC_RS2P, RVC_REG(RVC_RS1P) + RVC_IMM_LD, 8));
    // C.SW
    MATCH(6, c_store(cpu, RVC_REG(RVC_RS1P) + RVC_IMM_LW, 4, RVC_REG(RVC_RS2P)));
    // C.SD
    MATCH(7, c_store(cpu, RVC_REG(RVC_RS1P) + RVC_IMM_LD, 8, RVC_REG(RVC_RS2P)));
    DEFAULT(trap_raise(cpu, EXC_ILLEGAL_INST, inst));
    }
}

static void exec_c1_alu(cpu_t *cpu, u16 inst)
{
    u64 v1 = RVC_REG(RVC_RS1P);
    u64 v2 = RVC_REG(RVC_RS2P);

    switch (BITS(inst, 11, 10)) {
    // C.SRLI
    MATCH(0,
          RVC_SET(RVC_RS1P, v1 >> RVC_SHAMT);
          return);
    // C.SRAI
    MATCH(1,
          RVC_SET(RVC_RS1P, (u64)((i64)v1 >> RVC_SHAMT));
          return);
    // C.ANDI
    MATCH(2,
          RVC_SET(RVC_RS1P, v1 & (u64)RVC_IMM_CI);
          return);
    DEFAULT(break);
    }

    switch ((BITS(inst, 12, 12) << 2) | BITS(inst, 6, 5)) {
    // C.SUB
    MATCH(0, RVC_SET(RVC_RS1P, v1 - v2));
    // C.XOR
    MATCH(1, RVC_SET(RVC_RS1P, v1 ^ v2));
    // C.OR
    MATCH(2, RVC_SET(RVC_RS1P, v1 | v2));
    // C.AND
    MATCH(3, RVC_SET(RVC_RS1P, v1 & v2));
    // C.SUBW
    MATCH(4, RVC_SET(RVC_RS1P, (u64)(i64)(i32)(v1 - v2)));
    // C.ADDW
    MATCH(5, RVC_SET(RVC_RS1P, (u64)(i64)(i32)(v1 + v2)));
    DEFAULT(trap_raise(cpu, EXC_ILLEGAL_INST, inst));
    }
}

static void exec_c1_lui(cpu_t *cpu, u16 inst)
{
    if (RVC_RD == 2) {
        if (!RVC_IMM_16SP) {
            trap_raise(cpu, EXC_ILLEGAL_INST, inst);
            return;
        }
        RVC_SET(2, RVC_SP + (u64)RVC_IMM_16SP);
        return;
    }

    if (!RVC_IMM_CI) {
        trap_raise(cpu, EXC_ILLEGAL_INST, inst);
        return;
    }
    RVC_SET(RVC_RD, (u64)RVC_IMM_CI << 12);
}

static u64 exec_c1(cpu_t *cpu, u16 inst, u64 next_pc)
{
    switch (RVC_F3) {
    // C.NOP / C.ADDI
    MATCH(0, RVC_SET(RVC_RD, RVC_REG(RVC_RD) + (u64)RVC_IMM_CI));
    // C.ADDIW
    MATCH(1,
          if (!RVC_RD)
              trap_raise(cpu, EXC_ILLEGAL_INST, inst);
          else
              RVC_SET(RVC_RD, (u64)(i64)(i32)(RVC_REG(RVC_RD) + (u64)RVC_IMM_CI)));
    // C.LI
    MATCH(2, RVC_SET(RVC_RD, (u64)RVC_IMM_CI));
    // C.ADDI16SP / C.LUI
    MATCH(3, exec_c1_lui(cpu, inst));
    // C.SRLI / C.SRAI / C.ANDI / C.SUB..ADDW
    MATCH(4, exec_c1_alu(cpu, inst));
    // C.J
    MATCH(5, return cpu->pc + (u64)RVC_IMM_J);
    // C.BEQZ
    MATCH(6, return RVC_REG(RVC_RS1P) == 0 ? cpu->pc + (u64)RVC_IMM_B : next_pc);
    // C.BNEZ
    MATCH(7, return RVC_REG(RVC_RS1P) != 0 ? cpu->pc + (u64)RVC_IMM_B : next_pc);
    DEFAULT(trap_raise(cpu, EXC_ILLEGAL_INST, inst));
    }

    return cpu->trapped ? cpu->pc : next_pc;
}

static u64 exec_c2_cr(cpu_t *cpu, u16 inst, u64 next_pc)
{
    if (!BITS(inst, 12, 12)) {
        if (RVC_RS2 != 0) {
            // C.MV
            RVC_SET(RVC_RD, RVC_REG(RVC_RS2));
            return next_pc;
        }
        // C.JR
        if (!RVC_RD) {
            trap_raise(cpu, EXC_ILLEGAL_INST, inst);
            return cpu->pc;
        }
        return RVC_REG(RVC_RD) & ~1ULL;
    }

    if (RVC_RD == 0 && RVC_RS2 == 0) {
        // C.EBREAK
        trap_raise(cpu, EXC_BREAKPOINT, 0);
        return cpu->pc;
    }
    if (RVC_RS2 == 0) {
        // C.JALR
        u64 target = RVC_REG(RVC_RD) & ~1ULL;
        RVC_SET(1, next_pc);
        return target;
    }
    // C.ADD
    RVC_SET(RVC_RD, RVC_REG(RVC_RD) + RVC_REG(RVC_RS2));
    return next_pc;
}

static u64 exec_c2(cpu_t *cpu, u16 inst, u64 next_pc)
{
    switch (RVC_F3) {
    // C.SLLI
    MATCH(0, RVC_SET(RVC_RD, RVC_REG(RVC_RD) << RVC_SHAMT));
    // C.LWSP
    MATCH(2,
          if (!RVC_RD)
              trap_raise(cpu, EXC_ILLEGAL_INST, inst);
          else
              c_load(cpu, RVC_RD, RVC_SP + RVC_IMM_LWSP, 4));
    // C.LDSP
    MATCH(3,
          if (!RVC_RD)
              trap_raise(cpu, EXC_ILLEGAL_INST, inst);
          else
              c_load(cpu, RVC_RD, RVC_SP + RVC_IMM_LDSP, 8));
    // C.JR / C.MV / C.EBREAK / C.JALR / C.ADD
    MATCH(4, return exec_c2_cr(cpu, inst, next_pc));
    // C.SWSP
    MATCH(6, c_store(cpu, RVC_SP + RVC_IMM_SWSP, 4, RVC_REG(RVC_RS2)));
    // C.SDSP
    MATCH(7, c_store(cpu, RVC_SP + RVC_IMM_SDSP, 8, RVC_REG(RVC_RS2)));
    DEFAULT(trap_raise(cpu, EXC_ILLEGAL_INST, inst));
    }

    return cpu->trapped ? cpu->pc : next_pc;
}

u64 exec_16(cpu_t *cpu, u16 inst, u64 next_pc)
{
    switch (inst & 0x3u) {
    MATCH(0, exec_c0(cpu, inst));
    MATCH(1, return exec_c1(cpu, inst, next_pc));
    MATCH(2, return exec_c2(cpu, inst, next_pc));
    DEFAULT(trap_raise(cpu, EXC_ILLEGAL_INST, inst));
    }

    return cpu->trapped ? cpu->pc : next_pc;
}
