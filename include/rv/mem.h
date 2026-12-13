#pragma once

#include "rv/types.h"

#define DRAM_BASE 0x80000000ULL
#define DRAM_SIZE (128ULL * 1024 * 1024)

// clang-format off
void mem_init (void);
void mem_load (u64 pa, const void *src, u64 size);
u64  mem_read (u64 pa, u8 len);
void mem_write(u64 pa, u8 len, u64 val);
u8  *mem_dram (void);
// clang-format on
