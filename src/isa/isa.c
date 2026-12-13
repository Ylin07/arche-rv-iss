#include "rv/isa.h"

#include "internal.h"

#include "rv/csr.h"
#include "rv/mmu.h"

#include <string.h>

#define ICACHE_SIZE 4096
#define ICACHE_MASK (ICACHE_SIZE - 1)

typedef struct {
    u64    pc;
    u64    satp;
    inst_t inst;
    u8     priv;
    bool   valid;
} icache_entry_t;

static icache_entry_t icache[ICACHE_SIZE];

void isa_icache_flush(void)
{
    memset(icache, 0, sizeof(icache));
}

u64 isa_step(cpu_t *cpu)
{
    u64             pc   = cpu->pc;
    u64             satp = CSR_R(cpu, C_SATP);
    icache_entry_t *e    = &icache[(pc >> 1) & ICACHE_MASK];

    if (__builtin_expect(!e->valid || e->pc != pc || e->satp != satp || e->priv != (u8)cpu->priv, 0)) {
        u32 raw = mmu_fetch(cpu, pc);
        if (cpu->trapped) return cpu->pc;

        *e = (icache_entry_t){
            .pc    = pc,
            .satp  = satp,
            .inst  = ((raw & 3) != 3) ? decode_16((u16)raw) : decode_32(raw),
            .priv  = (u8)cpu->priv,
            .valid = true,
        };
    }

    return exec_inst(cpu, &e->inst);
}
