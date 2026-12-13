#include "rv/cpu.h"
#include "rv/dev.h"
#include "rv/loader.h"
#include "rv/mem.h"

#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    if (argc < 2) return 1;

    cpu_t cpu;
    u64   tohost = argc > 2 ? strtoull(argv[2], NULL, 0) : 0x80001000ULL;
    u64   steps  = argc > 3 ? strtoull(argv[3], NULL, 0) : 1000000;

    u64 entry = DRAM_BASE;

    mem_init();
    clint_init();
    plic_init();
    uart_init();
    virtio_blk_init(NULL);
    if (!elf_load(argv[1], &entry) && !bin_load(argv[1], DRAM_BASE)) return 1;
    cpu_reset(&cpu, entry);

    while (steps--) {
        cpu_step(&cpu);
        u64 result = mem_read(tohost, 4);
        if (result == 1) return 0;
        if (result != 0) {
            fprintf(stderr, "test failed: tohost=%llu\n", (unsigned long long)result);
            return 2;
        }
    }
    fprintf(stderr, "timeout pc=0x%016llx\n", (unsigned long long)cpu.pc);
    return 3;
}
