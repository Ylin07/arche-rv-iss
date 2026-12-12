#include "rv/mmu.h"

#include "rv/csr.h"
#include "rv/mem.h"
#include "rv/trap.h"

#define PAGE_SIZE 4096ULL
#define PAGE_MASK (PAGE_SIZE - 1)

u64 mmu_va2pa(cpu_t *cpu, u64 va, mmu_access_t access)
{
    u64    status = CSR_R(cpu, C_MSTATUS);
    u64    satp   = CSR_R(cpu, C_SATP);
    u64    mode   = BITS(satp, F_SATP_MODE);
    priv_t priv   = cpu->priv;

    if (priv == PRIV_M && access != MMU_FETCH && BITS(status, F_MPRV)) priv = (priv_t)BITS(status, F_MPP);

    if (priv == PRIV_M || mode == SATP_BARE) return va;

    if (mode != SATP_SV39 || (u64)SEXT(va, 39) != va) goto page_fault;

    u64 table = BITS(satp, F_SATP_PPN) << 12;
    for (int level = 2; level >= 0; level--) {
        u64 index = (va >> (12 + 9 * level)) & 0x1ff;
        u64 addr  = table + index * 8;

        if (addr < DRAM_BASE || addr - DRAM_BASE > DRAM_SIZE - 8) goto access_fault;
        u64 pte = mem_read64(addr);
        if (!(pte & PTE_V) || (!(pte & PTE_R) && (pte & PTE_W)) || BITS(pte, 63, 54)) goto page_fault;

        u64 base = BITS(pte, 53, 10) << 12;
        if (!(pte & (PTE_R | PTE_X))) {
            if (pte & (PTE_U | PTE_A | PTE_D)) goto page_fault;
            table = base;
            continue;
        }

        if (priv == PRIV_U && !(pte & PTE_U)) goto page_fault;
        if (priv == PRIV_S && (pte & PTE_U) && (access == MMU_FETCH || !BITS(status, F_SUM))) goto page_fault;

        switch (access) {
        case MMU_FETCH:
            if (!(pte & PTE_X)) goto page_fault;
            break;
        case MMU_LOAD:
            if (!(pte & PTE_R) && !(BITS(status, F_MXR) && (pte & PTE_X))) goto page_fault;
            break;
        case MMU_STORE:
            if (!(pte & PTE_W)) goto page_fault;
            break;
        }

        // A leaf at level 1/2 maps a 2 MiB/1 GiB aligned superpage.
        u64 offset_mask = (1ULL << (12 + 9 * level)) - 1;
        if (base & offset_mask) goto page_fault;

        // Single-hart hardware-managed A/D bits; update only after checks.
        u64 updated = pte | PTE_A | (access == MMU_STORE ? PTE_D : 0);
        if (updated != pte) mem_write64(addr, updated);
        return base | (va & offset_mask);
    }

page_fault:
    trap_raise(cpu,
               access == MMU_FETCH ? EXC_INST_PAGE_FAULT
                                   : (access == MMU_LOAD ? EXC_LOAD_PAGE_FAULT : EXC_STORE_PAGE_FAULT),
               va);
    return PA_INVALID;

access_fault:
    trap_raise(cpu,
               access == MMU_FETCH ? EXC_INST_ACCESS_FAULT
                                   : (access == MMU_LOAD ? EXC_LOAD_ACCESS_FAULT : EXC_STORE_ACCESS_FAULT),
               va);
    return PA_INVALID;
}

u32 mmu_fetch(cpu_t *cpu, u64 va)
{
    u64 pa = mmu_va2pa(cpu, va, MMU_FETCH);
    return cpu->trapped ? 0 : mem_read32(pa);
}

u64 mmu_load(cpu_t *cpu, u64 va, u8 len)
{
    if ((va & PAGE_MASK) + len <= PAGE_SIZE) {
        u64 pa = mmu_va2pa(cpu, va, MMU_LOAD);
        if (cpu->trapped) return 0;
        switch (len) {
        case 1: return mem_read8(pa);
        case 2: return mem_read16(pa);
        case 4: return mem_read32(pa);
        case 8: return mem_read64(pa);
        }
        return 0;
    }

    u64 n1  = PAGE_SIZE - (va & PAGE_MASK);
    u64 pa1 = mmu_va2pa(cpu, va, MMU_LOAD);
    if (cpu->trapped) return 0;
    u64 pa2 = mmu_va2pa(cpu, va + n1, MMU_LOAD);
    if (cpu->trapped) return 0;

    u64 val = 0;
    for (u8 i = 0; i < len; i++)
        val |= (u64)mem_read8(i < n1 ? pa1 + i : pa2 + i - n1) << (i * 8);
    return val;
}

void mmu_store(cpu_t *cpu, u64 va, u8 len, u64 val)
{
    if ((va & PAGE_MASK) + len <= PAGE_SIZE) {
        u64 pa = mmu_va2pa(cpu, va, MMU_STORE);
        if (cpu->trapped) return;
        switch (len) {
        case 1: mem_write8(pa, (u8)val); break;
        case 2: mem_write16(pa, (u16)val); break;
        case 4: mem_write32(pa, (u32)val); break;
        case 8: mem_write64(pa, val); break;
        }
        return;
    }

    u64 n1  = PAGE_SIZE - (va & PAGE_MASK);
    u64 pa1 = mmu_va2pa(cpu, va, MMU_STORE);
    if (cpu->trapped) return;
    u64 pa2 = mmu_va2pa(cpu, va + n1, MMU_STORE);
    if (cpu->trapped) return;

    for (u8 i = 0; i < len; i++)
        mem_write8(i < n1 ? pa1 + i : pa2 + i - n1, (u8)(val >> (i * 8)));
}
