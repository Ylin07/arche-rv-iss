#include "coremark.h"

extern void setStats(int enable);

volatile ee_s32 seed1_volatile = 0x0;
volatile ee_s32 seed2_volatile = 0x0;
volatile ee_s32 seed3_volatile = 0x66;
volatile ee_s32 seed4_volatile = ITERATIONS;
volatile ee_s32 seed5_volatile = 0;

ee_u32 default_num_contexts = 1;

static CORETIMETYPE start_time_val, stop_time_val;

static inline uint64_t read_mcycle(void)
{
    uint64_t val;
    __asm__ volatile("csrr %0, mcycle" : "=r"(val));
    return val;
}

void start_time(void)
{
    start_time_val = read_mcycle();
    setStats(1);
}

void stop_time(void)
{
    setStats(0);
    stop_time_val = read_mcycle();
}

CORE_TICKS get_time(void)
{
    return (CORE_TICKS)(stop_time_val - start_time_val);
}

secs_ret time_in_secs(CORE_TICKS ticks)
{
    return (secs_ret)(ticks / EE_TICKS_PER_SEC);
}

void portable_init(core_portable *p, int *argc, char *argv[])
{
    (void)argc;
    (void)argv;
    p->portable_id = 1;
}

void portable_fini(core_portable *p)
{
    p->portable_id = 0;
}
