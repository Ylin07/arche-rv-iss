#include "internal.h"

#include "rv/csr.h"
#include "rv/mmu.h"
#include "rv/trap.h"

#include <fenv.h>
#include <math.h>
#include <string.h>

#define F32_CNAN 0x7FC00000U
#define F64_CNAN 0x7FF8000000000000ULL
#define FP_NV    0x10
#define FP_NX    0x01

// RV64 NaN-boxing: single-precision values sit in low 32 bits with upper 32 bits all 1s.
static inline u64 fp_bits(const cpu_t *cpu, u8 r, bool is_d)
{
    u64 v = cpu->fregs[r];
    if (is_d) return v;
    return ((v >> 32) == 0xFFFFFFFFU) ? (u32)v : F32_CNAN;
}

static inline u64 fp_box(u64 b, bool is_d)
{
    return is_d ? b : (0xFFFFFFFF00000000ULL | (u32)b);
}

static inline float bits_to_f32(u32 b)
{
    float f;
    memcpy(&f, &b, 4);
    return f;
}

static inline double bits_to_f64(u64 b)
{
    double d;
    memcpy(&d, &b, 8);
    return d;
}

static inline double fp_val(u64 b, bool is_d)
{
    return is_d ? bits_to_f64(b) : (double)bits_to_f32((u32)b);
}

static inline float f32_arg(const cpu_t *cpu, u8 r)
{
    return bits_to_f32((u32)fp_bits(cpu, r, false));
}

static inline double f64_arg(const cpu_t *cpu, u8 r)
{
    return bits_to_f64(cpu->fregs[r]);
}

static inline u64 f32_pack(float f)
{
    u32 b;
    memcpy(&b, &f, 4);
    return fp_box(isnan(f) ? F32_CNAN : b, false);
}

static inline u64 f64_pack(double d)
{
    u64 b;
    memcpy(&b, &d, 8);
    return isnan(d) ? F64_CNAN : b;
}

static inline bool fp_is_snan(u64 b, bool is_d)
{
    u64 exp  = is_d ? 0x7FF0000000000000ULL : 0x7F800000U;
    u64 frac = is_d ? 0x000FFFFFFFFFFFFFULL : 0x007FFFFFU;
    u64 qbit = is_d ? 0x0008000000000000ULL : 0x00400000U;
    return (b & exp) == exp && (b & frac) && !(b & qbit);
}

static inline int fp_rm(const cpu_t *cpu, u8 rm)
{
    if (rm == 7) rm = (u8)((cpu->csrs[C_FCSR] >> 5) & 7);
    switch (rm) {
    MATCH(0, return FE_TONEAREST);
    MATCH(4, return FE_TONEAREST); // RMM
    MATCH(1, return FE_TOWARDZERO);
    MATCH(2, return FE_DOWNWARD);
    MATCH(3, return FE_UPWARD);
    DEFAULT(return -1);
    }
}

static inline u8 fp_flags(int ex)
{
    return (u8)(((ex & FE_INVALID) ? 0x10 : 0) | ((ex & FE_DIVBYZERO) ? 0x08 : 0) | ((ex & FE_OVERFLOW) ? 0x04 : 0) |
                ((ex & FE_UNDERFLOW) ? 0x02 : 0) | ((ex & FE_INEXACT) ? 0x01 : 0));
}

static inline void f_write(cpu_t *cpu, u8 rd, u64 val, u8 flags)
{
    cpu->fregs[rd] = val;
    cpu->csrs[C_FCSR] |= flags;
    cpu->csrs[C_MSTATUS] = BITS_SET(cpu->csrs[C_MSTATUS], F_FS, FS_DIRTY);
}

static inline u64 fp_nv(cpu_t *cpu, u64 val)
{
    cpu->csrs[C_FCSR] |= FP_NV;
    return val;
}

static void do_fp_mem(cpu_t *cpu, const inst_t *in)
{
    bool is_d = (in->op == OP_FLD || in->op == OP_FSD);
    u8   len  = is_d ? 8 : 4;

    if (in->op == OP_FLW || in->op == OP_FLD) {
        u64 v = mmu_load(cpu, RS1 + IMM, len);
        if (!cpu->trapped) f_write(cpu, in->rd, fp_box(v, is_d), 0);
        return;
    }

    cpu->res_valid = false;
    mmu_store(cpu, RS1 + IMM, len, is_d ? cpu->fregs[in->rs2] : (u32)cpu->fregs[in->rs2]);
}

static u64 fp_class(u64 b, bool is_d)
{
    u64 sign = is_d ? (b >> 63) : (b >> 31);
    u64 exp  = is_d ? ((b >> 52) & 0x7FF) : ((b >> 23) & 0xFF);
    u64 frac = is_d ? (b & 0x000FFFFFFFFFFFFFULL) : (b & 0x007FFFFFU);
    u64 emax = is_d ? 0x7FF : 0xFF;
    u64 qbit = is_d ? 0x0008000000000000ULL : 0x00400000U;

    if (exp == emax) {
        if (frac == 0) return sign ? (1ULL << 0) : (1ULL << 7); // -inf / +inf
        return (frac & qbit) ? (1ULL << 9) : (1ULL << 8);       // qNaN / sNaN
    }
    if (exp == 0) {
        if (frac == 0) return sign ? (1ULL << 3) : (1ULL << 4); // -0 / +0
        return sign ? (1ULL << 2) : (1ULL << 5);                // -sub / +sub
    }
    return sign ? (1ULL << 1) : (1ULL << 6); // -norm / +norm
}

static void do_sgnj(cpu_t *cpu, const inst_t *in, bool is_d)
{
    u64 a = fp_bits(cpu, in->rs1, is_d);
    u64 b = fp_bits(cpu, in->rs2, is_d);
    u64 s = is_d ? (1ULL << 63) : (1U << 31);
    u64 r = (in->sub == 0) ? ((a & ~s) | (b & s)) : (in->sub == 1) ? ((a & ~s) | (~b & s))
                                                                   : (a ^ (b & s));

    f_write(cpu, in->rd, fp_box(r, is_d), 0);
}

static void do_minmax(cpu_t *cpu, const inst_t *in, bool is_d)
{
    u64    ab     = fp_bits(cpu, in->rs1, is_d);
    u64    bb     = fp_bits(cpu, in->rs2, is_d);
    double a      = fp_val(ab, is_d);
    double b      = fp_val(bb, is_d);
    u8     flags  = (fp_is_snan(ab, is_d) || fp_is_snan(bb, is_d)) ? FP_NV : 0;
    bool   is_max = (in->sub == 1);
    u64    res;

    if (isnan(a) && isnan(b)) {
        res = is_d ? F64_CNAN : F32_CNAN;
    } else if (isnan(a)) {
        res = bb;
    } else if (isnan(b)) {
        res = ab;
    } else if (a == 0.0 && b == 0.0) {
        u64 s = is_d ? (1ULL << 63) : (1U << 31); // RISC-V: -0.0 < +0.0
        res   = ((ab ^ bb) & s) ? (is_max ? 0 : s) : ab;
    } else {
        res = (is_max ? (a > b) : (a < b)) ? ab : bb;
    }
    f_write(cpu, in->rd, fp_box(res, is_d), flags);
}

static void do_cmp(cpu_t *cpu, const inst_t *in, bool is_d)
{
    u64    ab  = fp_bits(cpu, in->rs1, is_d);
    u64    bb  = fp_bits(cpu, in->rs2, is_d);
    double a   = fp_val(ab, is_d);
    double b   = fp_val(bb, is_d);
    bool   nan = isnan(a) || isnan(b);

    if (in->sub == 2) { // FEQ: only sNaN raises NV
        if (fp_is_snan(ab, is_d) || fp_is_snan(bb, is_d)) cpu->csrs[C_FCSR] |= FP_NV;
        SET_RD(!nan && a == b);
        return;
    }
    if (nan) { // FLT / FLE: any NaN raises NV
        cpu->csrs[C_FCSR] |= FP_NV;
        SET_RD(0);
        return;
    }
    SET_RD((in->sub == 1) ? (a < b) : (a <= b));
}

static u64 fp_cvt_to_int(cpu_t *cpu, const inst_t *in)
{
    // rint() uses current rounding mode and raises FE_INEXACT when rounding occurs.
    double v   = fp_val(fp_bits(cpu, in->rs1, IMM != 0), IMM != 0);
    bool   nan = isnan(v);
    double r   = nan ? 0.0 : rint(v);
    u64    res = 0;

    switch (in->rs2) {
    case 0: // W
        if (nan || r > (double)INT32_MAX) return fp_nv(cpu, (u64)INT32_MAX);
        if (r < (double)INT32_MIN) return fp_nv(cpu, (u64)(i64)INT32_MIN);
        res = (u64)(i64)(i32)r;
        break;
    case 1: // WU
        if (nan || r > (double)UINT32_MAX) return fp_nv(cpu, (u64)(i64)(i32)UINT32_MAX);
        if (r < 0.0) return fp_nv(cpu, 0);
        res = (u64)(i64)(i32)(u32)r;
        break;
    case 2: // L
        if (nan || r >= 9223372036854775808.0) return fp_nv(cpu, (u64)INT64_MAX);
        if (r < -9223372036854775808.0) return fp_nv(cpu, (u64)INT64_MIN);
        res = (u64)(i64)r;
        break;
    default: // LU
        if (nan || r >= 18446744073709551616.0) return fp_nv(cpu, UINT64_MAX);
        if (r < 0.0) return fp_nv(cpu, 0);
        res = (u64)r;
        break;
    }
    if (fetestexcept(FE_INEXACT)) cpu->csrs[C_FCSR] |= FP_NX;
    return res;
}

static void do_cvt_from_int(cpu_t *cpu, const inst_t *in)
{
    u64 res;
    if (IMM) {
        double d;
        switch (in->rs2) {
        MATCH(0, d = (double)(i32)RS1);
        MATCH(1, d = (double)(u32)RS1);
        MATCH(2, d = (double)(i64)RS1);
        DEFAULT(d = (double)RS1);
        }
        res = f64_pack(d);
    } else {
        float f;
        switch (in->rs2) {
        MATCH(0, f = (float)(i32)RS1);
        MATCH(1, f = (float)(u32)RS1);
        MATCH(2, f = (float)(i64)RS1);
        DEFAULT(f = (float)RS1);
        }
        res = f32_pack(f);
    }
    f_write(cpu, in->rd, res, fp_flags(fetestexcept(FE_ALL_EXCEPT)));
}

__attribute__((noinline)) void exec_f(cpu_t *cpu, const inst_t *in)
{
    if (BITS(CSR_R(cpu, C_MSTATUS), F_FS) == FS_OFF) {
        trap_raise(cpu, EXC_ILLEGAL_INST, 0);
        return;
    }

    // LOAD / STORE
    if (in->op <= OP_FSD) {
        do_fp_mem(cpu, in);
        return;
    }

    // SIGN / MINMAX / CMP / MOVE / CLASS
    if (in->op >= OP_FSGNJ_S && in->op <= OP_FCLASS) {
        switch (in->op) {
        MATCH(OP_FSGNJ_S, do_sgnj(cpu, in, false));
        MATCH(OP_FSGNJ_D, do_sgnj(cpu, in, true));
        MATCH(OP_FMINMAX_S, do_minmax(cpu, in, false));
        MATCH(OP_FMINMAX_D, do_minmax(cpu, in, true));
        MATCH(OP_FCMP_S, do_cmp(cpu, in, false));
        MATCH(OP_FCMP_D, do_cmp(cpu, in, true));
        MATCH(OP_FMV_X_F, SET_RD(IMM ? cpu->fregs[in->rs1] : (u64)(i64)(i32)cpu->fregs[in->rs1]));
        MATCH(OP_FMV_F_X, f_write(cpu, in->rd, fp_box(RS1, IMM != 0), 0));
        MATCH(OP_FCLASS, SET_RD(fp_class(fp_bits(cpu, in->rs1, IMM != 0), IMM != 0)));
        DEFAULT((void)0);
        }
        return;
    }

    // ROUNDING MODE SETUP
    int fe = fp_rm(cpu, (in->op <= OP_FNMADD_D) ? (u8)IMM : in->sub);
    if (fe < 0) {
        trap_raise(cpu, EXC_ILLEGAL_INST, 0);
        return;
    }

    int saved = fegetround();
    fesetround(fe);
    feclearexcept(FE_ALL_EXCEPT);

    // CONVERT
    if (in->op == OP_FCVT_FI) {
        SET_RD(fp_cvt_to_int(cpu, in));
        fesetround(saved);
        return;
    }
    if (in->op == OP_FCVT_IF) {
        do_cvt_from_int(cpu, in);
        fesetround(saved);
        return;
    }

    // ARITHMETIC / FMA / FCVT.S<->D
    u64  res  = 0;
    bool is_d = (in->op >= OP_FMADD_D && in->op <= OP_FNMADD_D) || (in->op >= OP_FADD_D && in->op <= OP_FSQRT_D);

    if (in->op == OP_FCVT_FF) {
        res = IMM ? f64_pack((double)f32_arg(cpu, in->rs1)) : f32_pack((float)f64_arg(cpu, in->rs1));
    } else if (is_d) {
        double a = f64_arg(cpu, in->rs1), b = f64_arg(cpu, in->rs2), c = f64_arg(cpu, in->sub);
        switch (in->op) {
        MATCH(OP_FMADD_D, res = f64_pack(fma(a, b, c)));
        MATCH(OP_FMSUB_D, res = f64_pack(fma(a, b, -c)));
        MATCH(OP_FNMSUB_D, res = f64_pack(fma(-a, b, c)));
        MATCH(OP_FNMADD_D, res = f64_pack(fma(-a, b, -c)));
        MATCH(OP_FADD_D, res = f64_pack(a + b));
        MATCH(OP_FSUB_D, res = f64_pack(a - b));
        MATCH(OP_FMUL_D, res = f64_pack(a * b));
        MATCH(OP_FDIV_D, res = f64_pack(a / b));
        MATCH(OP_FSQRT_D, res = f64_pack(sqrt(a)));
        DEFAULT((void)0);
        }
    } else {
        float a = f32_arg(cpu, in->rs1), b = f32_arg(cpu, in->rs2), c = f32_arg(cpu, in->sub);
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
        DEFAULT((void)0);
        }
    }

    u8 flags = fp_flags(fetestexcept(FE_ALL_EXCEPT));
    fesetround(saved);
    f_write(cpu, in->rd, res, flags);
}
