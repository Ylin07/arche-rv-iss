#include "rv/bus.h"

#include "internal.h"

#include "rv/mem.h"

#define BUS_MAX_DEVS 16

static bus_dev_t devs[BUS_MAX_DEVS];
static unsigned  dev_count;

bool bus_register(bus_dev_t dev)
{
    if (dev_count >= BUS_MAX_DEVS || dev.size == 0) return false;
    devs[dev_count++] = dev;
    return true;
}

static const bus_dev_t *bus_find(u64 pa, u8 len)
{
    for (unsigned i = 0; i < dev_count; i++) {
        const bus_dev_t *d = &devs[i];
        if (pa >= d->base && d->size >= len && (pa - d->base) <= d->size - len) return d;
    }
    return NULL;
}

void mem_init(void)
{
    dev_count = 0;
    ram_init();
}

void mem_load(u64 pa, const void *src, u64 size)
{
    ram_load(pa, src, size);
}

u64 mem_read(u64 pa, u8 len)
{
    if (pa >= DRAM_BASE && (pa - DRAM_BASE) <= DRAM_SIZE - len) return ram_read(pa, len);
    const bus_dev_t *d = bus_find(pa, len);
    return (d && d->read) ? d->read(pa - d->base, len) : 0;
}

void mem_write(u64 pa, u8 len, u64 val)
{
    if (pa >= DRAM_BASE && (pa - DRAM_BASE) <= DRAM_SIZE - len) {
        ram_write(pa, len, val);
        return;
    }
    const bus_dev_t *d = bus_find(pa, len);
    if (d && d->write) d->write(pa - d->base, len, val);
}

u8 *mem_dram(void)
{
    return ram_dram();
}
