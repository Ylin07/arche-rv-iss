#include "rv/bus.h"
#include "rv/csr.h"
#include "rv/dev.h"
#include "rv/trap.h"

#include <string.h>

enum {
    CLINT_MSIP     = 0x0000,
    CLINT_MTIMECMP = 0x4000,
    CLINT_MTIME    = 0xBFF8,
};

static u32  msip;
static u64  mtimecmp = UINT64_MAX;
static u64  mtime;
static bool dirty;

static u64 reg_read(const void *reg, u64 reg_size, u64 off, u8 len)
{
    if (len > 8 || off > reg_size || len > reg_size - off) return 0;
    u64 val = 0;
    memcpy(&val, (const u8 *)reg + off, len);
    return val;
}

static void reg_write(void *reg, u64 reg_size, u64 off, u8 len, u64 val)
{
    if (len > 8 || off > reg_size || len > reg_size - off) return;
    memcpy((u8 *)reg + off, &val, len);
}

static u64 clint_read(u64 offset, u8 len)
{
    if (offset < CLINT_MSIP + 4) return reg_read(&msip, sizeof(msip), offset - CLINT_MSIP, len);
    if (offset >= CLINT_MTIMECMP && offset < CLINT_MTIMECMP + 8)
        return reg_read(&mtimecmp, sizeof(mtimecmp), offset - CLINT_MTIMECMP, len);
    if (offset >= CLINT_MTIME && offset < CLINT_MTIME + 8)
        return reg_read(&mtime, sizeof(mtime), offset - CLINT_MTIME, len);
    return 0;
}

static void clint_write(u64 offset, u8 len, u64 val)
{
    if (offset < CLINT_MSIP + 4) {
        reg_write(&msip, sizeof(msip), offset - CLINT_MSIP, len, val);
        msip &= 1;
        dirty = true;
    } else if (offset >= CLINT_MTIMECMP && offset < CLINT_MTIMECMP + 8) {
        reg_write(&mtimecmp, sizeof(mtimecmp), offset - CLINT_MTIMECMP, len, val);
        dirty = true;
    } else if (offset >= CLINT_MTIME && offset < CLINT_MTIME + 8) {
        reg_write(&mtime, sizeof(mtime), offset - CLINT_MTIME, len, val);
        dirty = true;
    }
}

void clint_init(void)
{
    msip     = 0;
    mtimecmp = UINT64_MAX;
    mtime    = 0;
    dirty    = true;
    bus_register((bus_dev_t){
        .base  = CLINT_BASE,
        .size  = CLINT_SIZE,
        .read  = clint_read,
        .write = clint_write,
    });
}

void clint_tick(cpu_t *cpu)
{
    mtime++;
    if (!dirty && mtime != mtimecmp) return;
    dirty = false;

    u64 mip = cpu->csrs[C_MIP];
    if (msip & 1)
        mip |= (1ULL << IRQ_MSIP);
    else
        mip &= ~(1ULL << IRQ_MSIP);

    if (mtime >= mtimecmp)
        mip |= (1ULL << IRQ_MTIP);
    else
        mip &= ~(1ULL << IRQ_MTIP);

    cpu->csrs[C_MIP] = mip;
}
