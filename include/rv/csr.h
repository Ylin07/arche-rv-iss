#pragma once

#include "rv/bits.h"
#include "rv/cpu.h"
#include "rv/types.h"

enum {
    C_FFLAGS = 0x001,
    C_FRM    = 0x002,
    C_FCSR   = 0x003,

    C_CYCLE   = 0xC00,
    C_TIME    = 0xC01,
    C_INSTRET = 0xC02,

    C_SSTATUS  = 0x100,
    C_SIE      = 0x104,
    C_STVEC    = 0x105,
    C_SSCRATCH = 0x140,
    C_SEPC     = 0x141,
    C_SCAUSE   = 0x142,
    C_STVAL    = 0x143,
    C_SIP      = 0x144,
    C_STIMECMP = 0x14D,
    C_SATP     = 0x180,

    C_MSTATUS  = 0x300,
    C_MISA     = 0x301,
    C_MEDELEG  = 0x302,
    C_MIDELEG  = 0x303,
    C_MIE      = 0x304,
    C_MTVEC    = 0x305,
    C_MENVCFG  = 0x30A,
    C_MSCRATCH = 0x340,
    C_MEPC     = 0x341,
    C_MCAUSE   = 0x342,
    C_MTVAL    = 0x343,
    C_MIP      = 0x344,
    C_TDATA1   = 0x7A1,
    C_MCYCLE   = 0xB00,
    C_MINSTRET = 0xB02,
    C_MHARTID  = 0xF14,
};

#define MISA_VAL ((2ULL << 62) | (1ULL << ('I' - 'A')) | (1ULL << ('M' - 'A')) | (1ULL << ('A' - 'A')) | \
                  (1ULL << ('F' - 'A')) | (1ULL << ('D' - 'A')) | (1ULL << ('C' - 'A')) |                \
                  (1ULL << ('S' - 'A')) | (1ULL << ('U' - 'A')))

#define MSTATUS_XL_MASK ((3ULL << 32) | (3ULL << 34))
#define MSTATUS_XL_VAL  ((2ULL << 32) | (2ULL << 34))
#define SSTATUS_MASK                                                                                       \
    ((1ULL << 1) | (1ULL << 5) | (1ULL << 8) | (3ULL << 13) | (3ULL << 15) | (1ULL << 18) | (1ULL << 19) | \
     (3ULL << 32) | (1ULL << 63))

#define MENVCFG_STCE (1ULL << 63)

#define SIE_MASK     ((1ULL << 1) | (1ULL << 5) | (1ULL << 9))
#define SIP_MASK     SIE_MASK

// Field in SSTATUS / MSTATUS
#define F_SIE  1, 1
#define F_MIE  3, 3
#define F_SPIE 5, 5
#define F_MPIE 7, 7
#define F_SPP  8, 8
#define F_MPP  12, 11
#define F_FS   14, 13
#define F_MPRV 17, 17
#define F_SUM  18, 18
#define F_MXR  19, 19
#define F_TVM  20, 20
#define F_TW   21, 21
#define F_TSR  22, 22
#define F_SD   63, 63

enum {
    FS_OFF   = 0,
    FS_DIRTY = 3,
};

static inline u16 csr_alias(u16 csr, u64 *mask)
{
    // clang-format off
    switch (csr) {
    case C_SSTATUS: *mask = SSTATUS_MASK; return C_MSTATUS;
    case C_SIE:     *mask = SIE_MASK;     return C_MIE;
    case C_SIP:     *mask = SIP_MASK;     return C_MIP;
    default:        *mask = ~0ULL;        return csr;
    }
    // clang-format on
}

static inline u64 csr_read(const cpu_t *cpu, u16 csr)
{
    u64 mask;
    u16 target = csr_alias(csr, &mask);

    switch (csr) {
    case C_MCYCLE:
    case C_CYCLE:    return cpu->cycle;
    case C_TIME:     return cpu->cycle;
    case C_MINSTRET:
    case C_INSTRET:  return cpu->instret;
    case C_MISA:     return MISA_VAL;
    case C_TDATA1:   return 0;
    case C_MHARTID:  return cpu->hartid;
    case C_FFLAGS:   return cpu->csrs[C_FCSR] & 0x1f;
    case C_FRM:      return (cpu->csrs[C_FCSR] >> 5) & 0x7;
    case C_FCSR:     return cpu->csrs[C_FCSR] & 0xff;
    }

    u64 val = cpu->csrs[target];
    if (target == C_MSTATUS) {
        val = (val & ~MSTATUS_XL_MASK) | MSTATUS_XL_VAL;
        val = BITS_SET(val, F_SD, BITS(val, F_FS) == FS_DIRTY);
    }
    return val & mask;
}

static inline void csr_write(cpu_t *cpu, u16 csr, u64 val)
{
    if (csr == C_MISA || csr == C_TDATA1) return;
    if (csr == C_MCYCLE) {
        cpu->cycle = val;
        return;
    }
    if (csr == C_MINSTRET) {
        cpu->instret = val - 1;
        return;
    }
    if (csr >= C_FFLAGS && csr <= C_FCSR) {
        u64 fcsr = cpu->csrs[C_FCSR];
        if (csr == C_FFLAGS)
            fcsr = (fcsr & ~0x1fULL) | (val & 0x1fULL);
        else if (csr == C_FRM)
            fcsr = (fcsr & ~0xe0ULL) | ((val & 0x7ULL) << 5);
        else
            fcsr = val & 0xffULL;
        cpu->csrs[C_FCSR]    = fcsr;
        cpu->csrs[C_MSTATUS] = BITS_SET(cpu->csrs[C_MSTATUS], F_FS, FS_DIRTY);
        return;
    }

    u64 mask;
    u16 target        = csr_alias(csr, &mask);
    cpu->csrs[target] = (cpu->csrs[target] & ~mask) | (val & mask);
}

// Fields and modes in SATP
#define F_SATP_MODE 63, 60
#define F_SATP_ASID 59, 44
#define F_SATP_PPN  43, 0

enum {
    SATP_BARE = 0,
    SATP_SV39 = 8,
};

#define CSR_PRIV(c)      ((priv_t)BITS((c), 9, 8))
#define CSR_RO(c)        (BITS((c), 11, 10) == 3)

#define CSR_R(cpu, c)    csr_read(cpu, (c))
#define CSR_W(cpu, c, v) csr_write(cpu, (c), (u64)(v))

bool csr_op(cpu_t *cpu, u16 csr, u64 *rval, u64 wval, u8 op);
