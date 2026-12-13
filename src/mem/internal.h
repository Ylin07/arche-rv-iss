#pragma once

#include "rv/types.h"

// clang-format off
void ram_init (void);
void ram_load (u64 pa, const void *src, u64 size);
u64  ram_read (u64 pa, u8 len);
void ram_write(u64 pa, u8 len, u64 val);
u8  *ram_dram (void);
// clang-format on
