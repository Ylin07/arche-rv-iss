#include "rv/bus.h"
#include "rv/loader.h"

#include <stdio.h>
#include <string.h>

u64 bin_load(const char *path, u64 pa)
{
    FILE *f = fopen(path, "rb");
    if (!f) return 0;

    u64 total = 0;
    u8  buf[4096];

    size_t n;
    while ((n = fread(buf, 1, sizeof(buf), f)) > 0) {
        u8 *dst = bus_map(pa + total, n);
        if (!dst) {
            total = 0;
            break;
        }
        memcpy(dst, buf, n);
        total += n;
    }

    if (ferror(f)) total = 0;
    fclose(f);
    return total;
}
