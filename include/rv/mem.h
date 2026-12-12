#pragma once

#include "rv/types.h"

#define DRAM_BASE 0x80000000ULL
#define DRAM_SIZE (128ULL * 1024 * 1024)

// clang-format off
void mem_init   (void);
void mem_load   (u64 pa, const void *src, u64 size);

u8   mem_read8  (u64 pa);
u16  mem_read16 (u64 pa);
u32  mem_read32 (u64 pa);
u64  mem_read64 (u64 pa);

void mem_write8 (u64 pa, u8 val);
void mem_write16(u64 pa, u16 val);
void mem_write32(u64 pa, u32 val);
void mem_write64(u64 pa, u64 val);
// clang-format on
