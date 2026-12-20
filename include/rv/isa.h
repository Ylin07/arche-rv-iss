#pragma once

#include "rv/cpu.h"
#include "rv/types.h"

// clang-format off
u64  isa_run         (cpu_t *cpu, u64 budget);
void isa_block_flush(void);
// clang-format on
