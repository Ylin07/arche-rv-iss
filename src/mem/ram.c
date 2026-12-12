#include "rv/mem.h"

#include <stdlib.h>
#include <string.h>

static u8 *dram;

void mem_init(void)
{
    dram = (u8 *)calloc(1, DRAM_SIZE);
}

void mem_load(u64 pa, const void *src, u64 size)
{
    if (pa >= DRAM_BASE && (pa - DRAM_BASE + size) <= DRAM_SIZE) {
        memcpy(dram + (pa - DRAM_BASE), src, size);
    }
}

static inline void *pa2host(u64 pa, u64 len)
{
    u64 offset = pa - DRAM_BASE;
    return (offset <= DRAM_SIZE - len) ? (dram + offset) : NULL;
}

#define UNALIGNED_READ(type, ptr)           \
    ({                                      \
        type val_;                          \
        memcpy(&val_, (ptr), sizeof(type)); \
        val_;                               \
    })

#define UNALIGNED_WRITE(type, ptr, val)     \
    do {                                    \
        type val_ = (val);                  \
        memcpy((ptr), &val_, sizeof(type)); \
    } while (0)

u8 mem_read8(u64 pa)
{
    void *p = pa2host(pa, 1);
    return p ? *(u8 *)p : 0;
}

u16 mem_read16(u64 pa)
{
    void *p = pa2host(pa, 2);
    return p ? UNALIGNED_READ(u16, p) : 0;
}

u32 mem_read32(u64 pa)
{
    void *p = pa2host(pa, 4);
    return p ? UNALIGNED_READ(u32, p) : 0;
}

u64 mem_read64(u64 pa)
{
    void *p = pa2host(pa, 8);
    return p ? UNALIGNED_READ(u64, p) : 0;
}

void mem_write8(u64 pa, u8 val)
{
    void *p = pa2host(pa, 1);
    if (p) *(u8 *)p = val;
}

void mem_write16(u64 pa, u16 val)
{
    void *p = pa2host(pa, 2);
    if (p) UNALIGNED_WRITE(u16, p, val);
}

void mem_write32(u64 pa, u32 val)
{
    void *p = pa2host(pa, 4);
    if (p) UNALIGNED_WRITE(u32, p, val);
}

void mem_write64(u64 pa, u64 val)
{
    void *p = pa2host(pa, 8);
    if (p) UNALIGNED_WRITE(u64, p, val);
}
