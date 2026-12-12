#include "internal.h"

#include "rv/mem.h"
#include "rv/mmu.h"
#include "rv/trap.h"

static u64 amo_calc(u64 old, u64 src, bool is_signed, u32 op)
{
    switch (op) {
    // AMOSWAP
    MATCH(0, return src);
    // AMOADD
    MATCH(1, return old + src);
    // AMOXOR
    MATCH(2, return old ^ src);
    // AMOAND
    MATCH(3, return old & src);
    // AMOOR
    MATCH(4, return old | src);
    // AMOMIN / AMOMINU
    MATCH(5, return is_signed ? ((i64)old < (i64)src ? old : src) : (old < src ? old : src));
    // AMOMAX / AMOMAXU
    MATCH(6, return is_signed ? ((i64)old > (i64)src ? old : src) : (old > src ? old : src));
    DEFAULT(return old);
    }
}

static void exec_amo(cpu_t *cpu, u32 inst, bool is_word)
{
    u64 addr  = VA_A;
    u64 align = is_word ? 0x3 : 0x7;

    if (addr & align) {
        trap_raise(cpu, (F5 == 0x2) ? EXC_LOAD_ADDR_MISALIGNED : EXC_STORE_ADDR_MISALIGNED, addr);
        return;
    }

    u64 pa = mmu_va2pa(cpu, addr, (F5 == 0x2) ? MMU_LOAD : MMU_STORE);
    if (cpu->trapped) return;

    // LR.W / LR.D
    if (F5 == 0x2) {
        cpu->res_addr  = pa;
        cpu->res_valid = true;
        SET_RD(is_word ? (u64)(i64)(i32)mem_read32(pa) : mem_read64(pa));
        return;
    }

    // SC.W / SC.D
    if (F5 == 0x3) {
        if (cpu->res_valid && cpu->res_addr == pa) {
            if (is_word)
                mem_write32(pa, (u32)RS2);
            else
                mem_write64(pa, RS2);
            SET_RD(0);
        } else {
            SET_RD(1);
        }
        cpu->res_valid = false;
        return;
    }

    // AMO.W / AMO.D
    u64 old   = is_word ? (u64)mem_read32(pa) : mem_read64(pa);
    u64 src   = is_word ? (u64)(u32)RS2 : RS2;
    u64 s_old = is_word ? (u64)(i64)(i32)old : old;
    u64 s_src = is_word ? (u64)(i64)(i32)src : src;
    u64 res;

    switch (F5) {
    // AMOSWAP
    MATCH(0x01, res = amo_calc(old, src, true, 0));
    // AMOADD
    MATCH(0x00, res = amo_calc(old, src, true, 1));
    // AMOXOR
    MATCH(0x04, res = amo_calc(old, src, true, 2));
    // AMOAND
    MATCH(0x0c, res = amo_calc(old, src, true, 3));
    // AMOOR
    MATCH(0x08, res = amo_calc(old, src, true, 4));
    // AMOMIN
    MATCH(0x10, res = amo_calc(s_old, s_src, true, 5));
    // AMOMAX
    MATCH(0x14, res = amo_calc(s_old, s_src, true, 6));
    // AMOMINU
    MATCH(0x18, res = amo_calc(old, src, false, 5));
    // AMOMAXU
    MATCH(0x1c, res = amo_calc(old, src, false, 6));
    DEFAULT(
        trap_raise(cpu, EXC_ILLEGAL_INST, inst);
        return);
    }

    if (is_word)
        mem_write32(pa, (u32)res);
    else
        mem_write64(pa, res);

    cpu->res_valid = false;
    SET_RD(s_old);
}

void exec_op_a(cpu_t *cpu, u32 inst)
{
    switch (F3) {
    MATCH(0x2, exec_amo(cpu, inst, true));
    MATCH(0x3, exec_amo(cpu, inst, false));
    DEFAULT(trap_raise(cpu, EXC_ILLEGAL_INST, inst));
    }
}
