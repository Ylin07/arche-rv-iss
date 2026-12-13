#include "internal.h"

#include "rv/csr.h"
#include "rv/mmu.h"
#include "rv/trap.h"

static u64 exec_sys_priv(cpu_t *cpu, u32 inst, u64 next_pc)
{
    switch (inst) {
    // ECALL
    MATCH(0x00000073, trap_raise(cpu, EXC_ECALL_BASE + cpu->priv, 0));
    // EBREAK
    MATCH(0x00100073, trap_raise(cpu, EXC_BREAKPOINT, 0));
    // SRET
    MATCH(0x10200073,
          trap_xret(cpu, PRIV_S);
          return cpu->pc);
    // MRET
    MATCH(0x30200073,
          trap_xret(cpu, PRIV_M);
          return cpu->pc);
    // WFI
    MATCH(0x10500073,
          if (cpu->priv < PRIV_M && BITS(CSR_R(cpu, C_MSTATUS), F_TW)) trap_raise(cpu, EXC_ILLEGAL_INST, inst));
    // SFENCE.VMA
    MATCH(0x12000073,
          if (cpu->priv == PRIV_U || (cpu->priv == PRIV_S && BITS(CSR_R(cpu, C_MSTATUS), F_TVM)))
              trap_raise(cpu, EXC_ILLEGAL_INST, inst);
          else
              mmu_flush_tlb());
    DEFAULT(trap_raise(cpu, EXC_ILLEGAL_INST, inst));
    }

    return cpu->trapped ? cpu->pc : next_pc;
}

static void exec_sys_csr(cpu_t *cpu, u32 inst)
{
    u16 csr     = BITS(inst, 31, 20);
    u8  op      = F3 & 0x3;
    u64 wval    = (F3 & 0x4) ? RS1_I : RS1;
    u64 old     = 0;
    u8  real_op = (op == 1 || wval != 0) ? op : 0;

    if (!csr_op(cpu, csr, &old, wval, real_op)) {
        trap_raise(cpu, EXC_ILLEGAL_INST, inst);
    } else {
        SET_RD(old);
    }
}

u64 exec_system(cpu_t *cpu, u32 inst, u64 next_pc)
{
    switch (F3) {
    // PRIVILEGED / SYSTEM TRAPS
    MATCH(0x0, return exec_sys_priv(cpu, inst, next_pc));
    // RESERVED
    MATCH(0x4, trap_raise(cpu, EXC_ILLEGAL_INST, inst));
    // CSR ACCESS (CSRRW, CSRRS, CSRRC, CSRRWI, CSRRSI, CSRRCI)
    DEFAULT(exec_sys_csr(cpu, inst));
    }

    return cpu->trapped ? cpu->pc : next_pc;
}
