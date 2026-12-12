#include "rv/loader.h"
#include "rv/mem.h"

#include <stdio.h>

u64 bin_load(const char *path, u64 pa)
{
    if (pa < DRAM_BASE || pa >= DRAM_BASE + DRAM_SIZE) return 0;

    FILE *f = fopen(path, "rb");
    if (!f) return 0;

    u64 max   = DRAM_SIZE - (pa - DRAM_BASE);
    u64 total = 0;
    u8  buf[4096];

    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
        if (n > max - total) {
            total = 0;
            break;
        }
        mem_load(pa + total, buf, n);
        total += n;
    }

    if (ferror(f)) total = 0;
    fclose(f);
    return total;
}
