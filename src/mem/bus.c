#include "rv/bus.h"

#include <stdlib.h>
#include <string.h>

#define BUS_MAX_DEVS 16

static u8       *dram;
static bus_dev_t devs[BUS_MAX_DEVS];
static unsigned  dev_count;

void bus_init(void)
{
    dev_count = 0;
    free(dram);
    dram = (u8 *)calloc(1, DRAM_SIZE);
}

bool bus_register(bus_dev_t dev)
{
    if (dev_count >= BUS_MAX_DEVS || dev.size == 0) return false;
    devs[dev_count++] = dev;
    return true;
}

u8 *bus_map(u64 pa, u64 len)
{
    if (pa < DRAM_BASE || len > DRAM_SIZE || (pa - DRAM_BASE) > DRAM_SIZE - len) return NULL;
    return dram + (pa - DRAM_BASE);
}

static const bus_dev_t *bus_find(u64 pa, u8 len)
{
    for (unsigned i = 0; i < dev_count; i++) {
        const bus_dev_t *d = &devs[i];
        if (pa >= d->base && d->size >= len && (pa - d->base) <= d->size - len) return d;
    }
    return NULL;
}

u64 bus_read(u64 pa, u8 len)
{
    if (len == 0 || len > 8) return 0;

    u8 *p = bus_map(pa, len);
    if (p) {
        u64 val = 0;
        memcpy(&val, p, len);
        return val;
    }

    const bus_dev_t *d = bus_find(pa, len);
    return (d && d->read) ? d->read(pa - d->base, len) : 0;
}

void bus_write(u64 pa, u8 len, u64 val)
{
    if (len == 0 || len > 8) return;

    u8 *p = bus_map(pa, len);
    if (p) {
        memcpy(p, &val, len);
        return;
    }

    const bus_dev_t *d = bus_find(pa, len);
    if (d && d->write) d->write(pa - d->base, len, val);
}
