#include "internal.h"

#include "rv/mem.h"
#include "rv/mmu.h"
#include "rv/trap.h"

static void exec_amo(cpu_t *cpu, u32 inst, bool is_word)
{
    u64 addr  = VA_A;
    u8  len   = is_word ? 4 : 8;
    u64 align = len - 1;

    if (addr & align) {
        trap_raise(cpu, (F5 == 0x2) ? EXC_LOAD_ADDR_MISALIGNED : EXC_STORE_ADDR_MISALIGNED, addr);
        return;
    }

    u64 pa = mmu_va2pa(cpu, addr, (F5 == 0x2) ? MMU_LOAD : MMU_STORE);
    if (cpu->trapped) return;

    // LR.W / LR.D
    if (F5 == 0x2) {
        u64 val        = mem_read(pa, len);
        cpu->res_addr  = pa;
        cpu->res_valid = true;
        SET_RD(is_word ? (u64)(i64)(i32)val : val);
        return;
    }

    // SC.W / SC.D
    if (F5 == 0x3) {
        if (cpu->res_valid && cpu->res_addr == pa) {
            mem_write(pa, len, RS2);
            SET_RD(0);
        } else {
            SET_RD(1);
        }
        cpu->res_valid = false;
        return;
    }

    // AMO.W / AMO.D
    u64 old   = mem_read(pa, len);
    u64 src   = is_word ? (u64)(u32)RS2 : RS2;
    u64 s_old = is_word ? (u64)(i64)(i32)old : old;
    u64 s_src = is_word ? (u64)(i64)(i32)src : src;
    u64 res;

    switch (F5) {
    // AMOSWAP
    MATCH(0x01, res = src);
    // AMOADD
    MATCH(0x00, res = old + src);
    // AMOXOR
    MATCH(0x04, res = old ^ src);
    // AMOAND
    MATCH(0x0c, res = old & src);
    // AMOOR
    MATCH(0x08, res = old | src);
    // AMOMIN
    MATCH(0x10, res = (i64)s_old < (i64)s_src ? old : src);
    // AMOMAX
    MATCH(0x14, res = (i64)s_old > (i64)s_src ? old : src);
    // AMOMINU
    MATCH(0x18, res = old < src ? old : src);
    // AMOMAXU
    MATCH(0x1c, res = old > src ? old : src);
    DEFAULT(
        trap_raise(cpu, EXC_ILLEGAL_INST, inst);
        return);
    }

    mem_write(pa, len, res);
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
