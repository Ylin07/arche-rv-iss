#include "internal.h"

#include "rv/mem.h"

#include <stdlib.h>
#include <string.h>

static u8 *dram;

void ram_init(void)
{
    free(dram);
    dram = (u8 *)calloc(1, DRAM_SIZE);
}

void ram_load(u64 pa, const void *src, u64 size)
{
    if (pa >= DRAM_BASE && size <= DRAM_SIZE - (pa - DRAM_BASE)) {
        memcpy(dram + (pa - DRAM_BASE), src, size);
    }
}

u64 ram_read(u64 pa, u8 len)
{
    u64 offset = pa - DRAM_BASE;
    if (pa < DRAM_BASE || len > 8 || offset > DRAM_SIZE - len) return 0;

    u64 val = 0;
    memcpy(&val, dram + offset, len);
    return val;
}

void ram_write(u64 pa, u8 len, u64 val)
{
    u64 offset = pa - DRAM_BASE;
    if (pa < DRAM_BASE || len > 8 || offset > DRAM_SIZE - len) return;

    memcpy(dram + offset, &val, len);
}

u8 *ram_dram(void)
{
    return dram;
}
