#pragma once

#include "rv/cpu.h"
#include "rv/types.h"

// clang-format off
u64  isa_step        (cpu_t *cpu);
void isa_icache_flush(void);
// clang-format on
