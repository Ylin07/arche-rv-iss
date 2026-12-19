#pragma once

#include "rv/cpu.h"

#define CLINT_BASE  0x02000000ULL
#define CLINT_SIZE  0x10000ULL

#define PLIC_BASE   0x0C000000ULL
#define PLIC_SIZE   0x400000ULL

#define UART_BASE   0x10000000ULL
#define UART_SIZE   0x100ULL

#define VIRTIO_BASE 0x10001000ULL
#define VIRTIO_SIZE 0x1000ULL

#define VIRTIO_IRQ  1
#define UART_IRQ    10

// clang-format off
void clint_init      (void);
void clint_bind_cycle(const u64 *cycle);
u64  clint_next_event(void);
void clint_tick      (cpu_t *cpu);

void plic_init       (void);
void plic_tick       (cpu_t *cpu);
void plic_set_irq    (u32 irq, bool level);

void uart_init       (void);
void uart_tick       (void);

void virtio_blk_init (const char *path);
// clang-format on
