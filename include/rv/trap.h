#pragma once

#include "rv/cpu.h"

#define INTERRUPT_BIT (1ULL << 63)

// interrupt cause codes
enum {
    IRQ_SSIP = 1,
    IRQ_MSIP = 3,
    IRQ_STIP = 5,
    IRQ_MTIP = 7,
    IRQ_SEIP = 9,
    IRQ_MEIP = 11,
};

// interrupt priority
static const u8 IRQ_PRIO[] = {
    IRQ_MEIP,
    IRQ_MSIP,
    IRQ_MTIP,
    IRQ_SEIP,
    IRQ_SSIP,
    IRQ_STIP,
};

// Trap causes
enum {
    EXC_INST_ADDR_MISALIGNED = 0,
    EXC_INST_ACCESS_FAULT    = 1,
    EXC_ILLEGAL_INST         = 2,
    EXC_BREAKPOINT           = 3,

    EXC_LOAD_ADDR_MISALIGNED  = 4,
    EXC_LOAD_ACCESS_FAULT     = 5,
    EXC_STORE_ADDR_MISALIGNED = 6,
    EXC_STORE_ACCESS_FAULT    = 7,

    EXC_ECALL_BASE = 8,

    EXC_INST_PAGE_FAULT  = 12,
    EXC_LOAD_PAGE_FAULT  = 13,
    EXC_STORE_PAGE_FAULT = 15,
};

// clang-format off
void trap_raise          (cpu_t *cpu, u64 cause, u64 tval);
void trap_xret           (cpu_t *cpu, priv_t from);
bool trap_check_interrupt(cpu_t *cpu);
// clang-format on
