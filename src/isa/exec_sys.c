#include "internal.h"

#include "rv/bits.h"
#include "rv/csr.h"
#include "rv/isa.h"
#include "rv/mmu.h"
#include "rv/trap.h"

u64 exec_sys(cpu_t *cpu, const inst_t *in, u64 next_pc)
{
    u32 raw = (u32)IMM;

    if (in->op == OP_CSR) {
        u16 csr     = (u16)BITS(raw, 31, 20);
        u8  op      = in->sub & 0x3;
        u64 wval    = (in->sub & 0x4) ? in->rs1 : RS1;
        u64 old     = 0;
        u8  real_op = (op == 1 || wval != 0) ? op : 0;

        if (!csr_op(cpu, csr, &old, wval, real_op))
            trap_raise(cpu, EXC_ILLEGAL_INST, raw);
        else
            SET_RD(old);
        return cpu->trapped ? cpu->pc : next_pc;
    }

    // SFENCE.VMA (ignore rs1/rs2)
    if ((raw & 0xFE007FFFu) == 0x12000073u) {
        if (cpu->priv == PRIV_U || (cpu->priv == PRIV_S && BITS(CSR_R(cpu, C_MSTATUS), F_TVM)))
            trap_raise(cpu, EXC_ILLEGAL_INST, raw);
        else {
            mmu_flush_tlb();
            isa_icache_flush();
        }
        return cpu->trapped ? cpu->pc : next_pc;
    }

    switch (raw) {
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
          if (cpu->priv < PRIV_M && BITS(CSR_R(cpu, C_MSTATUS), F_TW)) trap_raise(cpu, EXC_ILLEGAL_INST, raw));
    DEFAULT(trap_raise(cpu, EXC_ILLEGAL_INST, raw));
    }

    return cpu->trapped ? cpu->pc : next_pc;
}
