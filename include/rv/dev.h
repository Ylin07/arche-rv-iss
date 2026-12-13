#pragma once

#include "rv/cpu.h"

#define CLINT_BASE 0x02000000ULL
#define CLINT_SIZE 0x10000ULL

#define UART_BASE  0x10000000ULL
#define UART_SIZE  0x100ULL

// clang-format off
void clint_init(void);
void clint_tick(cpu_t *cpu);
void uart_init (void);
// clang-format on
