#include "rv/bus.h"
#include "rv/csr.h"
#include "rv/dev.h"
#include "rv/trap.h"

#include <string.h>

#define PLIC_NUM_IRQS 32
#define PLIC_NUM_CTXS 2

enum {
    PLIC_PRIORITY_END  = PLIC_NUM_IRQS * 4,
    PLIC_PENDING       = 0x001000,
    PLIC_ENABLE_BASE   = 0x002000,
    PLIC_ENABLE_STRIDE = 0x80,
    PLIC_CTX_BASE      = 0x200000,
    PLIC_CTX_STRIDE    = 0x1000,
};

static u32  prio[PLIC_NUM_IRQS];
static u32  pending;
static u32  claimed;
static u32  enable[PLIC_NUM_CTXS];
static u32  threshold[PLIC_NUM_CTXS];
static bool dirty;

static u32 plic_best_irq(unsigned ctx)
{
    u32 active    = ((pending & ~claimed) & enable[ctx]) & ~1u;
    u32 best_irq  = 0;
    u32 best_prio = threshold[ctx];

    while (active) {
        u32 irq = (u32)__builtin_ctz(active);
        active &= active - 1;

        if (prio[irq] > best_prio) {
            best_prio = prio[irq];
            best_irq  = irq;
        }
    }
    return best_irq;
}

static u64 plic_read(u64 offset, u8 len)
{
    (void)len;

    if (offset < PLIC_PRIORITY_END) return prio[offset >> 2];
    if (offset == PLIC_PENDING) return pending;

    if (offset >= PLIC_ENABLE_BASE && offset < PLIC_ENABLE_BASE + PLIC_NUM_CTXS * PLIC_ENABLE_STRIDE) {
        u64 rel = offset - PLIC_ENABLE_BASE;
        if ((rel % PLIC_ENABLE_STRIDE) == 0) return enable[rel / PLIC_ENABLE_STRIDE];
        return 0;
    }

    if (offset >= PLIC_CTX_BASE && offset < PLIC_CTX_BASE + PLIC_NUM_CTXS * PLIC_CTX_STRIDE) {
        unsigned ctx = (unsigned)((offset - PLIC_CTX_BASE) / PLIC_CTX_STRIDE);
        u64      reg = (offset - PLIC_CTX_BASE) % PLIC_CTX_STRIDE;
        if (reg == 0) return threshold[ctx];
        if (reg == 4) {
            u32 irq = plic_best_irq(ctx);
            if (irq) {
                pending &= ~(1u << irq);
                claimed |= (1u << irq);
                dirty = true;
            }
            return irq;
        }
    }

    return 0;
}

static void plic_write(u64 offset, u8 len, u64 val)
{
    (void)len;
    u32 v = (u32)val;

    if (offset < PLIC_PRIORITY_END) {
        u32 irq = (u32)(offset >> 2);
        if (irq > 0) {
            prio[irq] = v & 0x7;
            dirty     = true;
        }
        return;
    }

    if (offset >= PLIC_ENABLE_BASE && offset < PLIC_ENABLE_BASE + PLIC_NUM_CTXS * PLIC_ENABLE_STRIDE) {
        u64 rel = offset - PLIC_ENABLE_BASE;
        if ((rel % PLIC_ENABLE_STRIDE) == 0) {
            enable[rel / PLIC_ENABLE_STRIDE] = v & ~1u;
            dirty                            = true;
        }
        return;
    }

    if (offset >= PLIC_CTX_BASE && offset < PLIC_CTX_BASE + PLIC_NUM_CTXS * PLIC_CTX_STRIDE) {
        unsigned ctx = (unsigned)((offset - PLIC_CTX_BASE) / PLIC_CTX_STRIDE);
        u64      reg = (offset - PLIC_CTX_BASE) % PLIC_CTX_STRIDE;
        if (reg == 0) {
            threshold[ctx] = v & 0x7;
            dirty          = true;
        } else if (reg == 4 && v > 0 && v < PLIC_NUM_IRQS) {
            claimed &= ~(1u << v);
            dirty = true;
        }
    }
}

void plic_set_irq(u32 irq, bool level)
{
    if (irq == 0 || irq >= PLIC_NUM_IRQS) return;
    if (level)
        pending |= (1u << irq);
    else
        pending &= ~(1u << irq);
    dirty = true;
}

void plic_init(void)
{
    memset(prio, 0, sizeof(prio));
    memset(enable, 0, sizeof(enable));
    memset(threshold, 0, sizeof(threshold));
    pending = 0;
    claimed = 0;
    dirty   = true;

    bus_register((bus_dev_t){
        .base  = PLIC_BASE,
        .size  = PLIC_SIZE,
        .read  = plic_read,
        .write = plic_write,
    });
}

void plic_tick(cpu_t *cpu)
{
    if (!dirty) return;
    dirty = false;

    u64 mip = cpu->csrs[C_MIP];

    if (plic_best_irq(0))
        mip |= (1ULL << IRQ_MEIP);
    else
        mip &= ~(1ULL << IRQ_MEIP);

    if (plic_best_irq(1))
        mip |= (1ULL << IRQ_SEIP);
    else
        mip &= ~(1ULL << IRQ_SEIP);

    cpu->csrs[C_MIP] = mip;
}
