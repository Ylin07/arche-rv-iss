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
    INST_ADDR_MISALIGNED = 0,
    INST_ACCESS_FAULT    = 1,
    ILLEGAL_INSN         = 2,
    BREAKPOINT           = 3,

    LOAD_ADDR_MISALIGNED  = 4,
    LOAD_ACCESS_FAULT     = 5,
    STORE_ADDR_MISALIGNED = 6,
    STORE_ACCESS_FAULT    = 7,

    ECALL_BASE = 8,

    INST_PAGE_FAULT  = 12,
    LOAD_PAGE_FAULT  = 13,
    STORE_PAGE_FAULT = 15,
};

// clang-format off
void cpu_trap           (cpu_t *cpu, u64 cause, u64 tval);
void cpu_xret           (cpu_t *cpu, priv_t from);
bool cpu_check_interrupt(cpu_t *cpu);
// clang-format on
