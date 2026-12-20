#include "internal.h"

#include "rv/csr.h"
#include "rv/mmu.h"
#include "rv/trap.h"

void exec_f(cpu_t *cpu, const inst_t *in)
{
    if (BITS(CSR_R(cpu, C_MSTATUS), F_FS) == FS_OFF) {
        trap_raise(cpu, EXC_ILLEGAL_INST, (u32)IMM);
        return;
    }

    u64  addr = RS1 + IMM;
    bool is_d = (in->op == OP_FLD || in->op == OP_FSD);
    u8   len  = is_d ? 8 : 4;

    if (in->op == OP_FLW || in->op == OP_FLD) {
        u64 v = mmu_load(cpu, addr, len);
        if (cpu->trapped) return;
        cpu->fregs[in->rd]   = is_d ? v : (0xFFFFFFFF00000000ULL | (u32)v);
        cpu->csrs[C_MSTATUS] = BITS_SET(cpu->csrs[C_MSTATUS], F_FS, FS_DIRTY);
        return;
    }

    cpu->res_valid = false;
    mmu_store(cpu, addr, len, is_d ? cpu->fregs[in->rs2] : (u32)cpu->fregs[in->rs2]);
}
