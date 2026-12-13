#pragma once

#include "rv/types.h"

typedef struct {
    u64 base;
    u64 size;
    u64 (*read)(u64 offset, u8 len);
    void (*write)(u64 offset, u8 len, u64 val);
} bus_dev_t;

bool bus_register(bus_dev_t dev);
