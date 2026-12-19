#pragma once

#include "rv/types.h"

#define DRAM_BASE 0x80000000ULL
#define DRAM_SIZE (128ULL * 1024 * 1024)

typedef struct {
    u64 base;
    u64 size;
    u64 (*read)(u64 offset, u8 len);
    void (*write)(u64 offset, u8 len, u64 val);
} bus_dev_t;

// clang-format off
void bus_init    (void);
bool bus_register(bus_dev_t dev);
u8  *bus_map     (u64 pa, u64 len);
u64  bus_read    (u64 pa, u8 len);
void bus_write   (u64 pa, u8 len, u64 val);
// clang-format on
