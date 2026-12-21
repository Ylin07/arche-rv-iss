#include "internal.h"

#include "rv/csr.h"
#include "rv/mmu.h"
#include "rv/trap.h"

#include <fenv.h>
#include <math.h>
#include <string.h>

#define F32_CNAN 0x7FC00000U
#define F64_CNAN 0x7FF8000000000000ULL

static inline float f32_get(const cpu_t *cpu, u8 r)
{
    u32   b = ((cpu->fregs[r] >> 32) == 0xFFFFFFFFU) ? (u32)cpu->fregs[r] : F32_CNAN;
    float f;
    memcpy(&f, &b, 4);
    return f;
}

static inline double f64_get(const cpu_t *cpu, u8 r)
{
    double d;
    memcpy(&d, &cpu->fregs[r], 8);
    return d;
}

static inline u64 f32_pack(float f)
{
    u32 b;
    memcpy(&b, &f, 4);
    return 0xFFFFFFFF00000000ULL | (isnan(f) ? F32_CNAN : b);
}

static inline u64 f64_pack(double d)
{
    u64 b;
    memcpy(&b, &d, 8);
    return isnan(d) ? F64_CNAN : b;
}

static inline int fp_rm(const cpu_t *cpu, u8 rm)
{
    if (rm == 7) rm = (u8)((cpu->csrs[C_FCSR] >> 5) & 7);
    switch (rm) {
    case 0:
    case 4:  return FE_TONEAREST; // RNE / RMM
    case 1:  return FE_TOWARDZERO;
    case 2:  return FE_DOWNWARD;
    case 3:  return FE_UPWARD;
    default: return -1;
    }
}

static inline u8 fp_flags(int ex)
{
    return (u8)(((ex & FE_INVALID) ? 0x10 : 0) | ((ex & FE_DIVBYZERO) ? 0x08 : 0) | ((ex & FE_OVERFLOW) ? 0x04 : 0) |
                ((ex & FE_UNDERFLOW) ? 0x02 : 0) | ((ex & FE_INEXACT) ? 0x01 : 0));
}

static inline void fs_dirty(cpu_t *cpu)
{
    cpu->csrs[C_MSTATUS] = BITS_SET(cpu->csrs[C_MSTATUS], F_FS, FS_DIRTY);
}

static void exec_fp_mem(cpu_t *cpu, const inst_t *in)
{
    u64  addr = RS1 + IMM;
    bool is_d = (in->op == OP_FLD || in->op == OP_FSD);
    u8   len  = is_d ? 8 : 4;

    if (in->op == OP_FLW || in->op == OP_FLD) {
        u64 v = mmu_load(cpu, addr, len);
        if (cpu->trapped) return;
        cpu->fregs[in->rd] = is_d ? v : (0xFFFFFFFF00000000ULL | (u32)v);
        fs_dirty(cpu);
        return;
    }

    cpu->res_valid = false;
    mmu_store(cpu, addr, len, is_d ? cpu->fregs[in->rs2] : (u32)cpu->fregs[in->rs2]);
}

void exec_f(cpu_t *cpu, const inst_t *in)
{
    if (BITS(CSR_R(cpu, C_MSTATUS), F_FS) == FS_OFF) {
        trap_raise(cpu, EXC_ILLEGAL_INST, 0);
        return;
    }

    if (in->op <= OP_FSD) {
        exec_fp_mem(cpu, in);
        return;
    }

    bool is_fma = (in->op <= OP_FNMADD_D);
    int  fe     = fp_rm(cpu, is_fma ? (u8)IMM : in->sub);
    if (fe < 0) {
        trap_raise(cpu, EXC_ILLEGAL_INST, 0);
        return;
    }

    int    saved = fegetround();
    float  a = f32_get(cpu, in->rs1), b = f32_get(cpu, in->rs2), c = f32_get(cpu, in->sub);
    double da = f64_get(cpu, in->rs1), db = f64_get(cpu, in->rs2), dc = f64_get(cpu, in->sub);
    u64    res = 0;

    fesetround(fe);
    feclearexcept(FE_ALL_EXCEPT);

    switch (in->op) {
    MATCH(OP_FMADD_S, res = f32_pack(fmaf(a, b, c)));
    MATCH(OP_FMSUB_S, res = f32_pack(fmaf(a, b, -c)));
    MATCH(OP_FNMSUB_S, res = f32_pack(fmaf(-a, b, c)));
    MATCH(OP_FNMADD_S, res = f32_pack(fmaf(-a, b, -c)));
    MATCH(OP_FADD_S, res = f32_pack(a + b));
    MATCH(OP_FSUB_S, res = f32_pack(a - b));
    MATCH(OP_FMUL_S, res = f32_pack(a * b));
    MATCH(OP_FDIV_S, res = f32_pack(a / b));
    MATCH(OP_FSQRT_S, res = f32_pack(sqrtf(a)));

    MATCH(OP_FMADD_D, res = f64_pack(fma(da, db, dc)));
    MATCH(OP_FMSUB_D, res = f64_pack(fma(da, db, -dc)));
    MATCH(OP_FNMSUB_D, res = f64_pack(fma(-da, db, dc)));
    MATCH(OP_FNMADD_D, res = f64_pack(fma(-da, db, -dc)));
    MATCH(OP_FADD_D, res = f64_pack(da + db));
    MATCH(OP_FSUB_D, res = f64_pack(da - db));
    MATCH(OP_FMUL_D, res = f64_pack(da * db));
    MATCH(OP_FDIV_D, res = f64_pack(da / db));
    MATCH(OP_FSQRT_D, res = f64_pack(sqrt(da)));
    DEFAULT((void)0);
    }

    cpu->csrs[C_FCSR] |= fp_flags(fetestexcept(FE_ALL_EXCEPT));
    fesetround(saved);
    cpu->fregs[in->rd] = res;
    fs_dirty(cpu);
}
