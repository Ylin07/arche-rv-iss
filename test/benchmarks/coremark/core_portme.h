#ifndef CORE_PORTME_H
#define CORE_PORTME_H

#include <stddef.h>
#include <stdint.h>

#ifndef HAS_FLOAT
#define HAS_FLOAT 0
#endif
#ifndef HAS_TIME_H
#define HAS_TIME_H 0
#endif
#ifndef USE_CLOCK
#define USE_CLOCK 0
#endif
#ifndef HAS_STDIO
#define HAS_STDIO 0
#endif
#ifndef HAS_PRINTF
#define HAS_PRINTF 0
#endif

#define COMPILER_VERSION "GCC " __VERSION__
#ifndef COMPILER_FLAGS
#define COMPILER_FLAGS "-O2 -march=rv64gc -DNO_FP"
#endif
#define MEM_LOCATION "STATIC"

typedef signed short   ee_s16;
typedef unsigned short ee_u16;
typedef int32_t        ee_s32;
typedef uint32_t       ee_u32;
typedef uint64_t       ee_ptr_int;
typedef unsigned char  ee_u8;
typedef size_t         ee_size_t;

#define align_mem(x)   (void *)(4 + (((ee_ptr_int)(x) - 1) & ~(ee_ptr_int)3))

#define CORETIMETYPE   uint64_t
typedef uint64_t       CORE_TICKS;
typedef ee_u32         secs_ret;

#define SEED_METHOD    SEED_VOLATILE
#define MEM_METHOD     MEM_STATIC
#define MULTITHREAD    1
#define MAIN_HAS_NOARGC 1
#define MAIN_HAS_NORETURN 0
#define HAS_INLINE     1
#define CORE_DEBUG     0
#define COMPILER_REQUIRES_SORT_RETURN 0

#ifndef ITERATIONS
#define ITERATIONS 500
#endif

#define PERFORMANCE_RUN 1
#define EE_TICKS_PER_SEC 1000000ULL

extern ee_u32 default_num_contexts;

typedef struct CORE_PORTABLE_S {
    ee_u8 portable_id;
} core_portable;

void       start_time(void);
void       stop_time(void);
CORE_TICKS get_time(void);
secs_ret   time_in_secs(CORE_TICKS ticks);
void       portable_init(core_portable *p, int *argc, char *argv[]);
void       portable_fini(core_portable *p);

extern int printf(const char *fmt, ...);
#define ee_printf printf

#endif
