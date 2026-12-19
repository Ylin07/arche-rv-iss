#include "rv/bus.h"
#include "rv/cpu.h"
#include "rv/dev.h"
#include "rv/loader.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    if (argc < 2) return 1;

    const char *image = argv[1];
    const char *disk  = NULL;
    int         arg   = 2;

    if (arg + 1 < argc && strcmp(argv[arg], "--disk") == 0) {
        disk = argv[arg + 1];
        arg += 2;
    }

    cpu_t cpu;
    u64   entry = DRAM_BASE;

    bus_init();
    clint_init();
    plic_init();
    uart_init();
    virtio_blk_init(disk);

    if (!elf_load(image, &entry) && !bin_load(image, DRAM_BASE)) return 1;
    cpu_reset(&cpu, entry);

    if (arg >= argc) {
        for (;;)
            cpu_run(&cpu, 1024);
    }

    u64 tohost = strtoull(argv[arg], NULL, 0);
    u64 steps  = (arg + 1 < argc) ? strtoull(argv[arg + 1], NULL, 0) : 1000000;

    while (steps) {
        u64 n = steps < 1024 ? steps : 1024;
        cpu_run(&cpu, n);
        steps -= n;
        u64 result = bus_read(tohost, 4);
        if (result == 1) return 0;
        if (result != 0) {
            fprintf(stderr, "test failed: tohost=%llu\n", (unsigned long long)result);
            return 2;
        }
    }
    fprintf(stderr, "timeout pc=0x%016llx\n", (unsigned long long)cpu.pc);
    return 3;
}
