#include "internal.h"

void exec_m(cpu_t *cpu, const inst_t *in)
{
    if (in->op == OP_MW) {
        i32 s1 = (i32)RS1, s2 = (i32)RS2;
        u32 u1 = (u32)RS1, u2 = (u32)RS2;

        switch (in->sub) {
        MATCH(0x0, SET_RD((i64)(i32)((u32)s1 * (u32)s2)));
        MATCH(0x4, SET_RD(s2 == 0 ? -1 : (s1 == INT32_MIN && s2 == -1) ? (i32)INT32_MIN
                                                                       : (i32)(s1 / s2)));
        MATCH(0x5, SET_RD(u2 == 0 ? -1 : (i32)(u1 / u2)));
        MATCH(0x6, SET_RD(s2 == 0 ? (i32)s1 : (s1 == INT32_MIN && s2 == -1) ? 0
                                                                            : (i32)(s1 % s2)));
        MATCH(0x7, SET_RD(u2 == 0 ? (i32)u1 : (i32)(u1 % u2)));
        DEFAULT((void)0);
        }
        return;
    }

    switch (in->sub) {
    MATCH(0x0, SET_RD(RS1 * RS2));
    MATCH(0x1, SET_RD(((i128)(i64)RS1 * (i128)(i64)RS2) >> 64));
    MATCH(0x2, SET_RD(((i128)(i64)RS1 * (u128)RS2) >> 64));
    MATCH(0x3, SET_RD(((u128)RS1 * (u128)RS2) >> 64));
    MATCH(0x4, SET_RD(RS2 == 0 ? UINT64_MAX : ((i64)RS1 == INT64_MIN && (i64)RS2 == -1) ? RS1
                                                                                        : (u64)((i64)RS1 / (i64)RS2)));
    MATCH(0x5, SET_RD(RS2 == 0 ? UINT64_MAX : RS1 / RS2));
    MATCH(0x6, SET_RD(RS2 == 0 ? RS1 : ((i64)RS1 == INT64_MIN && (i64)RS2 == -1) ? 0
                                                                                 : (u64)((i64)RS1 % (i64)RS2)));
    MATCH(0x7, SET_RD(RS2 == 0 ? RS1 : RS1 % RS2));
    DEFAULT((void)0);
    }
}
