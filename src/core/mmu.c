#include "rv/mmu.h"

#include "rv/bus.h"
#include "rv/csr.h"
#include "rv/trap.h"

#include <string.h>

#define PAGE_SIZE 4096ULL
#define PAGE_MASK (PAGE_SIZE - 1)
#define TLB_SIZE  256
#define TLB_MASK  (TLB_SIZE - 1)

typedef struct {
    u64  vpn;
    u64  ppn;
    u64  satp;
    u8  *host;
    u8   perm;
    u8   priv;
    u8   flags;
    bool valid;
} tlb_entry_t;

static tlb_entry_t tlb[TLB_SIZE];

void mmu_flush_tlb(void)
{
    memset(tlb, 0, sizeof(tlb));
}

static inline tlb_entry_t *tlb_lookup(u64 vpn, u64 satp, priv_t priv, u8 flags, mmu_access_t access)
{
    tlb_entry_t *e = &tlb[vpn & TLB_MASK];
    if (e->valid && e->vpn == vpn && e->satp == satp && e->priv == (u8)priv && e->flags == flags &&
        (e->perm & (1u << access))) {
        return e;
    }
    return NULL;
}

static inline u8 *mmu_host(const cpu_t *cpu, u64 va, mmu_access_t access)
{
    u64 satp = CSR_R(cpu, C_SATP);
    if (BITS(satp, F_SATP_MODE) == SATP_BARE) return bus_map(va & ~PAGE_MASK, PAGE_SIZE);

    u64    status = CSR_R(cpu, C_MSTATUS);
    priv_t priv   = cpu->priv;
    if (priv == PRIV_M && access != MMU_FETCH && BITS(status, F_MPRV)) priv = (priv_t)BITS(status, F_MPP);
    if (priv == PRIV_M) return bus_map(va & ~PAGE_MASK, PAGE_SIZE);

    u8           flags = (u8)(BITS(status, F_SUM) | (BITS(status, F_MXR) << 1));
    tlb_entry_t *e     = tlb_lookup(va >> 12, satp, priv, flags, access);
    return e ? e->host : NULL;
}

u64 mmu_va2pa(cpu_t *cpu, u64 va, mmu_access_t access)
{
    u64 satp = CSR_R(cpu, C_SATP);
    u64 mode = BITS(satp, F_SATP_MODE);
    if (mode == SATP_BARE) return va;

    u64    status = CSR_R(cpu, C_MSTATUS);
    priv_t priv   = cpu->priv;
    if (priv == PRIV_M && access != MMU_FETCH && BITS(status, F_MPRV)) priv = (priv_t)BITS(status, F_MPP);
    if (priv == PRIV_M) return va;

    u64          vpn   = va >> 12;
    u8           flags = (u8)(BITS(status, F_SUM) | (BITS(status, F_MXR) << 1));
    tlb_entry_t *e     = tlb_lookup(vpn, satp, priv, flags, access);
    if (e) return e->ppn | (va & PAGE_MASK);

    if (mode != SATP_SV39 || (u64)SEXT(va, 39) != va) goto page_fault;

    u64 table = BITS(satp, F_SATP_PPN) << 12;
    for (int level = 2; level >= 0; level--) {
        u64 index = (va >> (12 + 9 * level)) & 0x1ff;
        u64 addr  = table + index * 8;
        u8 *p     = bus_map(addr, 8);
        if (!p) goto access_fault;

        u64 pte;
        memcpy(&pte, p, 8);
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
        if (updated != pte) memcpy(p, &updated, 8);

        u64 pa   = base | (va & offset_mask);
        u64 ppn  = pa & ~PAGE_MASK;
        u8  perm = 0;
        if ((pte & PTE_X) && !(priv == PRIV_S && (pte & PTE_U))) perm |= (1u << MMU_FETCH);
        if ((pte & PTE_R) || (BITS(status, F_MXR) && (pte & PTE_X))) perm |= (1u << MMU_LOAD);
        if ((pte & PTE_W) && (updated & PTE_D)) perm |= (1u << MMU_STORE);

        tlb[vpn & TLB_MASK] = (tlb_entry_t){
            .vpn   = vpn,
            .ppn   = ppn,
            .satp  = satp,
            .host  = bus_map(ppn, PAGE_SIZE),
            .perm  = perm,
            .priv  = (u8)priv,
            .flags = flags,
            .valid = true,
        };
        return pa;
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

static u16 mmu_fetch16(cpu_t *cpu, u64 va)
{
    u64 pa = mmu_va2pa(cpu, va, MMU_FETCH);
    return cpu->trapped ? 0 : (u16)bus_read(pa, 2);
}

u32 mmu_fetch(cpu_t *cpu, u64 va)
{
    u64 off = va & PAGE_MASK;
    if (off <= PAGE_SIZE - 4) {
        u8 *hp = mmu_host(cpu, va, MMU_FETCH);
        u32 inst;
        if (hp) {
            memcpy(&inst, hp + off, 4);
        } else {
            u64 pa = mmu_va2pa(cpu, va, MMU_FETCH);
            if (cpu->trapped) return 0;
            inst = (u32)bus_read(pa, 4);
        }
        return (inst & 3) != 3 ? (inst & 0xffffu) : inst;
    }

    u16 lo = mmu_fetch16(cpu, va);
    if (cpu->trapped || (lo & 3) != 3) return lo;
    u16 hi = mmu_fetch16(cpu, va + 2);
    return cpu->trapped ? 0 : ((u32)lo | ((u32)hi << 16));
}

u64 mmu_load(cpu_t *cpu, u64 va, u8 len)
{
    u64 off = va & PAGE_MASK;
    if (off + len <= PAGE_SIZE) {
        u8 *hp = mmu_host(cpu, va, MMU_LOAD);
        if (hp) {
            u64 val = 0;
            memcpy(&val, hp + off, len);
            return val;
        }
        u64 pa = mmu_va2pa(cpu, va, MMU_LOAD);
        return cpu->trapped ? 0 : bus_read(pa, len);
    }

    u64 n1  = PAGE_SIZE - off;
    u64 pa1 = mmu_va2pa(cpu, va, MMU_LOAD);
    if (cpu->trapped) return 0;
    u64 pa2 = mmu_va2pa(cpu, va + n1, MMU_LOAD);
    if (cpu->trapped) return 0;

    u64 val = 0;
    for (u8 i = 0; i < len; i++)
        val |= bus_read(i < n1 ? pa1 + i : pa2 + i - n1, 1) << (i * 8);
    return val;
}

void mmu_store(cpu_t *cpu, u64 va, u8 len, u64 val)
{
    u64 off = va & PAGE_MASK;
    if (off + len <= PAGE_SIZE) {
        u8 *hp = mmu_host(cpu, va, MMU_STORE);
        if (hp) {
            memcpy(hp + off, &val, len);
            return;
        }
        u64 pa = mmu_va2pa(cpu, va, MMU_STORE);
        if (!cpu->trapped) bus_write(pa, len, val);
        return;
    }

    u64 n1  = PAGE_SIZE - off;
    u64 pa1 = mmu_va2pa(cpu, va, MMU_STORE);
    if (cpu->trapped) return;
    u64 pa2 = mmu_va2pa(cpu, va + n1, MMU_STORE);
    if (cpu->trapped) return;

    for (u8 i = 0; i < len; i++)
        bus_write(i < n1 ? pa1 + i : pa2 + i - n1, 1, (u8)(val >> (i * 8)));
}
