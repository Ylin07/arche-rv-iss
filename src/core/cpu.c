#include "rv/cpu.h"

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
    isa_icache_flush();
}

void cpu_step(cpu_t *cpu)
{
    cpu->trapped = false;
    cpu->cycle++;
    clint_tick(cpu);
    uart_tick();
    plic_tick(cpu);

    if (trap_check_interrupt(cpu)) return;

    u64 next_pc = isa_step(cpu);

    if (!cpu->trapped) {
        cpu->instret++;
        cpu->pc = next_pc;
    }
}

void cpu_run(cpu_t *cpu, u64 count)
{
    while (count) {
        clint_tick(cpu);
        uart_tick();
        plic_tick(cpu);
        if (trap_check_interrupt(cpu)) {
            count--;
            continue;
        }

        u64 slice = clint_next_event();
        if (slice == 0) slice = 1;
        if (slice > MAX_SLICE) slice = MAX_SLICE;
        if (slice > count) slice = count;
        count -= slice;

        while (slice--) {
            cpu->trapped = false;
            cpu->cycle++;
            u64 next_pc = isa_step(cpu);
            if (!cpu->trapped) {
                cpu->instret++;
                cpu->pc = next_pc;
            }
        }
    }
}
