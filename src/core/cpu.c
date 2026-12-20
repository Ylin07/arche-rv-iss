#include "rv/cpu.h"

#include "rv/csr.h"
#include "rv/dev.h"
#include "rv/isa.h"
#include "rv/mmu.h"
#include "rv/trap.h"

#include <stdbool.h>
#include <string.h>

#define MAX_SLICE 1024

void cpu_reset(cpu_t *cpu, u64 reset_pc)
{
    memset(cpu, 0, sizeof(*cpu));
    cpu->pc   = reset_pc;
    cpu->priv = PRIV_M;
    clint_bind_cycle(&cpu->cycle);
    mmu_flush_tlb();
    isa_block_flush();
}

static void cpu_tick(cpu_t *cpu)
{
    clint_tick(cpu);
    if (cpu->csrs[C_MENVCFG] & MENVCFG_STCE) {
        if (cpu->cycle >= cpu->csrs[C_STIMECMP])
            cpu->csrs[C_MIP] |= (1ULL << IRQ_STIP);
        else
            cpu->csrs[C_MIP] &= ~(1ULL << IRQ_STIP);
    }
    uart_tick();
    plic_tick(cpu);
}

static u64 next_event(const cpu_t *cpu)
{
    u64 d = clint_next_event();
    if (cpu->csrs[C_MENVCFG] & MENVCFG_STCE) {
        u64 cmp = cpu->csrs[C_STIMECMP];
        u64 s   = (cpu->cycle >= cmp) ? UINT64_MAX : (cmp - cpu->cycle);
        if (s < d) d = s;
    }
    return d;
}

void cpu_step(cpu_t *cpu)
{
    cpu->trapped = false;
    cpu_tick(cpu);

    if (trap_check_interrupt(cpu)) {
        cpu->cycle++;
        return;
    }

    isa_run(cpu, 1);
}

void cpu_run(cpu_t *cpu, u64 count)
{
    while (count) {
        cpu_tick(cpu);
        if (trap_check_interrupt(cpu)) {
            count--;
            continue;
        }

        u64 slice = next_event(cpu);
        if (slice == 0) slice = 1;
        if (slice > MAX_SLICE) slice = MAX_SLICE;
        if (slice > count) slice = count;
        count -= slice;

        while (slice)
            slice -= isa_run(cpu, slice);
    }
}
